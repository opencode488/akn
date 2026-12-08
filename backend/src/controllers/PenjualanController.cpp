#include "controllers/PenjualanController.hpp"
#include "engine/AccountingEngine.hpp"
#include "engine/DbJournalService.hpp"

#include <sstream>
#include <stdexcept>
#include <vector>

namespace semesta::controllers {

using service::DbJournalService;
using engine::AccountingEngine;
using engine::JurnalLine;
using engine::Permission;
using engine::PeriodeStatus;
using engine::StockLayer;

static int salesNetDays(const std::string& termin) {
    if (termin.find("n/30") != std::string::npos) return 30;
    return 0;
}

static std::vector<StockLayer> loadLayersForSku(const std::shared_ptr<drogon::orm::Transaction>& trans, int64_t skuId) {
    auto res = trans->execSqlSync(
        "SELECT layer_id, sku_id, CAST(tgl_masuk AS CHAR) AS tgl, qty_sisa, harga_pokok, COALESCE(batch_seri, '') AS batch "
        "FROM tb_stok_layer WHERE sku_id = ? AND qty_sisa > 0 ORDER BY tgl_masuk ASC, layer_id ASC",
        skuId
    );
    std::vector<StockLayer> layers;
    for (const auto& r : res) {
        StockLayer l;
        l.layer_id = r["layer_id"].as<int64_t>();
        l.sku_id = r["sku_id"].as<int64_t>();
        l.tgl_masuk = r["tgl"].as<std::string>();
        l.qty_sisa = r["qty_sisa"].as<int>();
        l.harga_pokok = r["harga_pokok"].as<int64_t>();
        l.batch_seri = r["batch"].as<std::string>();
        layers.push_back(l);
    }
    return layers;
}

struct SaleLineOutcome {
    std::string akunPers;
    std::string namaItem;
    int64_t hppTotal = 0;
};

static SaleLineOutcome consumeStockAndComputeHpp(
    const std::shared_ptr<drogon::orm::Transaction>& trans,
    engine::Role role,
    PeriodeStatus periodeStatus,
    int64_t penjualanId,
    int64_t detailId,
    int64_t skuId,
    int qty,
    const std::string& batchSeri,
    const std::string& tanggal,
    const std::string& noBukti,
    const std::string& createdBy
) {
    auto itemRes = trans->execSqlSync(
        "SELECT nama_item, metode_valuasi, kode_akun_persediaan, stok_total, nilai_total "
        "FROM tb_item WHERE sku_id = ? FOR UPDATE",
        skuId
    );
    if (itemRes.empty()) throw std::runtime_error("SKU tidak ditemukan.");
    std::string namaItem = itemRes[0]["nama_item"].as<std::string>();
    std::string metodeStr = itemRes[0]["metode_valuasi"].as<std::string>();
    std::string akunPers = itemRes[0]["kode_akun_persediaan"].as<std::string>();
    int stokLama = itemRes[0]["stok_total"].as<int>();
    int64_t nilaiLama = itemRes[0]["nilai_total"].as<int64_t>();

    auto layers = loadLayersForSku(trans, skuId);
    auto metode = AccountingEngine::parseMetodeValuasi(metodeStr);

    auto hppRes = AccountingEngine::hitungHppPersediaan(
        role, periodeStatus, skuId, metode, qty, batchSeri, layers, nilaiLama, stokLama
    );
    if (!hppRes.success) {
        throw std::runtime_error(hppRes.message);
    }

    // Update qty_sisa pada tb_stok_layer
    for (const auto& ul : hppRes.updated_layers) {
        trans->execSqlSync("UPDATE tb_stok_layer SET qty_sisa = ? WHERE layer_id = ?", ul.qty_sisa, ul.layer_id);
    }

    int stokBaru = stokLama - qty;
    int64_t nilaiBaru = std::max<int64_t>(0, nilaiLama - hppRes.total_hpp);
    trans->execSqlSync("UPDATE tb_item SET stok_total = ?, nilai_total = ? WHERE sku_id = ?", stokBaru, nilaiBaru, skuId);

    std::ostringstream layerInfo;
    for (size_t i = 0; i < hppRes.consumed.size(); ++i) {
        if (i > 0) layerInfo << "; ";
        layerInfo << "Layer#" << hppRes.consumed[i].layer_id << " (" << hppRes.consumed[i].qty_taken << " x " << hppRes.consumed[i].harga_pokok << ")";
    }

    trans->execSqlSync(
        "INSERT INTO tb_hpp (penjualan_id, penjualan_detail_id, sku_id, metode, qty, hpp_satuan, hpp_total, layer_info, created_by) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
        penjualanId, detailId, skuId, metodeStr, qty, hppRes.unit_hpp_avg, hppRes.total_hpp, layerInfo.str(), createdBy
    );
    trans->execSqlSync(
        "UPDATE tb_penjualan_detail SET hpp_total = ? WHERE detail_id = ?",
        hppRes.total_hpp, detailId
    );
    trans->execSqlSync(
        "INSERT INTO tb_kartu_stok_detail (sku_id, tanggal, no_bukti, jenis_mutasi, qty_masuk, qty_keluar, "
        "harga_satuan, total_nilai, saldo_qty, saldo_nilai, keterangan, created_by) "
        "VALUES (?, ?, ?, 'KELUAR', 0, ?, ?, ?, ?, ?, ?, ?)",
        skuId, tanggal, noBukti, qty, hppRes.unit_hpp_avg, hppRes.total_hpp, stokBaru, nilaiBaru,
        "Penjualan " + noBukti + " (" + metodeStr + ")", createdBy
    );

    DbJournalService::checkAndCreateRopSpp(trans, skuId, createdBy);
    return {akunPers, namaItem, hppRes.total_hpp};
}

void PenjualanController::listPenjualan(const drogon::HttpRequestPtr& req,
                                        std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role == engine::Role::HR) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "ROLE_HR tidak memiliki akses penjualan."));
        return;
    }

    auto res = db->execSqlSync(
        "SELECT p.trx_id, p.no_so, p.no_faktur, p.no_sj, CAST(p.tanggal AS CHAR) AS tgl, "
        "CAST(p.jatuh_tempo AS CHAR) AS jt, p.termin, p.jenis_jual, p.status_dok, "
        "p.subtotal, p.retur_total, p.diskon_diberikan, p.denda_diterima, p.total_neto, p.sisa_piutang, "
        "p.keterangan, p.is_historical, p.created_by, c.kode_customer, c.nama_customer "
        "FROM tb_penjualan p JOIN tb_customer c ON p.partner_id = c.customer_id "
        "ORDER BY p.tanggal DESC, p.trx_id DESC"
    );

    auto detRes = db->execSqlSync(
        "SELECT d.trx_id, d.sku_id, d.kode_akun_persediaan, d.deskripsi, d.qty, d.harga_jual, d.subtotal, d.hpp_total, d.batch_seri, "
        "COALESCE(i.kode_sku, '') AS kode_sku FROM tb_penjualan_detail d LEFT JOIN tb_item i ON d.sku_id = i.sku_id"
    );
    Json::Value detMap;
    for (const auto& d : detRes) {
        std::string key = std::to_string(d["trx_id"].as<int64_t>());
        Json::Value item;
        item["sku_id"] = d["sku_id"].isNull() ? Json::Value() : Json::Value(static_cast<Json::Int64>(d["sku_id"].as<int64_t>()));
        item["kode_sku"] = d["kode_sku"].as<std::string>();
        item["deskripsi"] = d["deskripsi"].as<std::string>();
        item["qty"] = d["qty"].as<int>();
        item["harga_jual"] = static_cast<Json::Int64>(d["harga_jual"].as<int64_t>());
        item["subtotal"] = static_cast<Json::Int64>(d["subtotal"].as<int64_t>());
        item["hpp_total"] = static_cast<Json::Int64>(d["hpp_total"].as<int64_t>());
        item["batch_seri"] = d["batch_seri"].isNull() ? "" : d["batch_seri"].as<std::string>();
        detMap[key].append(item);
    }

    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        int64_t id = r["trx_id"].as<int64_t>();
        o["trx_id"] = static_cast<Json::Int64>(id);
        o["no_so"] = r["no_so"].as<std::string>();
        o["no_faktur"] = r["no_faktur"].isNull() ? "" : r["no_faktur"].as<std::string>();
        o["no_sj"] = r["no_sj"].isNull() ? "" : r["no_sj"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["jatuh_tempo"] = r["jt"].isNull() ? "" : r["jt"].as<std::string>();
        o["termin"] = r["termin"].as<std::string>();
        o["jenis_jual"] = r["jenis_jual"].as<std::string>();
        o["status_dok"] = r["status_dok"].as<std::string>();
        o["subtotal"] = static_cast<Json::Int64>(r["subtotal"].as<int64_t>());
        o["retur_total"] = static_cast<Json::Int64>(r["retur_total"].as<int64_t>());
        o["diskon_diberikan"] = static_cast<Json::Int64>(r["diskon_diberikan"].as<int64_t>());
        o["denda_diterima"] = static_cast<Json::Int64>(r["denda_diterima"].as<int64_t>());
        o["total_neto"] = static_cast<Json::Int64>(r["total_neto"].as<int64_t>());
        o["sisa_piutang"] = static_cast<Json::Int64>(r["sisa_piutang"].as<int64_t>());
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        o["kode_customer"] = r["kode_customer"].as<std::string>();
        o["nama_customer"] = r["nama_customer"].as<std::string>();
        o["is_historical"] = r["is_historical"].as<int>() == 1;
        o["details"] = detMap.isMember(std::to_string(id)) ? detMap[std::to_string(id)] : Json::Value(Json::arrayValue);
        arr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PenjualanController::createSo(const drogon::HttpRequestPtr& req,
                                   std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::SALES_CREATE_SO, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED. Pembuatan Sales Order ditolak."));
        return;
    }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("customer_id") || !json->isMember("items") || (*json)["items"].empty()) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "customer_id dan items wajib diisi."));
        return;
    }
    int64_t custId = (*json)["customer_id"].asInt64();
    std::string tanggal = json->get("tanggal", "2026-11-25").asString();
    std::string ket = json->get("keterangan", "Sales Order barang dagangan").asString();

    auto cRes = db->execSqlSync("SELECT termin FROM tb_customer WHERE customer_id = ?", custId);
    if (cRes.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Customer tidak ditemukan.")); return; }
    std::string termin = json->get("termin", cRes[0]["termin"].as<std::string>()).asString();
    if (termin == "Tunai") termin = "n/30";
    std::string jt = AccountingEngine::addDays(tanggal, salesNetDays(termin) > 0 ? salesNetDays(termin) : 30);

    auto trans = db->newTransaction();
    try {
        std::string noSo = DbJournalService::nextDocNumber(db, "tb_penjualan", "no_so", "SO-");
        int64_t subtotalAll = 0;
        for (const auto& it : (*json)["items"]) {
            int qty = it["qty"].asInt();
            int64_t harga = it["harga_jual"].asInt64();
            if (qty <= 0 || harga <= 0) throw std::runtime_error("Qty dan harga jual harus > 0.");
            subtotalAll += static_cast<int64_t>(qty) * harga;
        }

        auto hdrRes = trans->execSqlSync(
            "INSERT INTO tb_penjualan (no_so, periode_id, partner_id, tanggal, jatuh_tempo, termin, "
            "jenis_jual, status_dok, subtotal, total_neto, sisa_piutang, keterangan, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, 'KREDIT', 'DIPESAN', ?, ?, ?, ?, ?)",
            noSo, periode.periode_id, custId, tanggal, jt, termin, subtotalAll, subtotalAll, subtotalAll, ket, user.username
        );
        int64_t trxId = static_cast<int64_t>(hdrRes.insertId());

        for (const auto& it : (*json)["items"]) {
            int64_t skuId = it["sku_id"].asInt64();
            int qty = it["qty"].asInt();
            int64_t harga = it["harga_jual"].asInt64();
            std::string batch = it.get("batch_seri", "").asString();
            auto itemRes = trans->execSqlSync("SELECT nama_item, kode_akun_persediaan FROM tb_item WHERE sku_id = ?", skuId);
            if (itemRes.empty()) throw std::runtime_error("SKU tidak ditemukan.");
            trans->execSqlSync(
                "INSERT INTO tb_penjualan_detail (trx_id, sku_id, kode_akun_persediaan, deskripsi, qty, harga_jual, subtotal, batch_seri, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                trxId, skuId, itemRes[0]["kode_akun_persediaan"].as<std::string>(), itemRes[0]["nama_item"].as<std::string>(),
                qty, harga, static_cast<int64_t>(qty) * harga, batch, user.username
            );
        }

        Json::Value body;
        body["ok"] = true;
        body["trx_id"] = static_cast<Json::Int64>(trxId);
        body["no_so"] = noSo;
        body["status_dok"] = "DIPESAN";
        body["total"] = static_cast<Json::Int64>(subtotalAll);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PENJUALAN_SO", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PenjualanController::kirimSo(const drogon::HttpRequestPtr& req,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                  int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::SALES_APPROVE_SJ, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED."));
        return;
    }

    auto hdr = db->execSqlSync(
        "SELECT trx_id, no_so, status_dok, CAST(tanggal AS CHAR) AS tgl, subtotal "
        "FROM tb_penjualan WHERE trx_id = ?", trxId
    );
    if (hdr.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Sales Order tidak ditemukan.")); return; }
    if (hdr[0]["status_dok"].as<std::string>() != "DIPESAN") {
        cb(DbJournalService::errorResponse(drogon::k409Conflict, "Sales Order sudah dikirim atau lunas."));
        return;
    }

    auto json = req->getJsonObject();
    std::string tglKirim = (json && json->isMember("tanggal")) ? (*json)["tanggal"].asString() : hdr[0]["tgl"].as<std::string>();
    int64_t totalJual = hdr[0]["subtotal"].as<int64_t>();

    auto trans = db->newTransaction();
    try {
        std::string noFak = DbJournalService::nextDocNumber(db, "tb_penjualan", "no_faktur", "FJ-");
        std::string noSj = DbJournalService::nextDocNumber(db, "tb_penjualan", "no_sj", "SJ-");

        auto dets = trans->execSqlSync(
            "SELECT detail_id, sku_id, qty, COALESCE(batch_seri, '') AS batch FROM tb_penjualan_detail WHERE trx_id = ?",
            trxId
        );

        std::vector<JurnalLine> lines = {
            {"1.1.2.01", "Piutang Dagang", totalJual, 0, "Faktur " + noFak},
            {"4.1.1.01", "Penjualan", 0, totalJual, "Pengakuan pendapatan barang"}
        };

        int64_t totalHpp = 0;
        for (const auto& d : dets) {
            if (d["sku_id"].isNull()) continue;
            auto out = consumeStockAndComputeHpp(
                trans, user.role, periode.status, trxId, d["detail_id"].as<int64_t>(),
                d["sku_id"].as<int64_t>(), d["qty"].as<int>(), d["batch"].as<std::string>(),
                tglKirim, noFak, user.username
            );
            totalHpp += out.hppTotal;
            lines.push_back({"5.1.1.01", "Harga Pokok Penjualan", out.hppTotal, 0, "HPP " + out.namaItem});
            lines.push_back({out.akunPers, "Persediaan", 0, out.hppTotal, "Keluar stok " + out.namaItem});
        }

        trans->execSqlSync(
            "UPDATE tb_penjualan SET no_faktur = ?, no_sj = ?, status_dok = 'TERKIRIM' WHERE trx_id = ?",
            noFak, noSj, trxId
        );

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tglKirim, noFak, "EVT_SO_KREDIT", "PENJUALAN", trxId,
            "Pengiriman SO Arrival (" + noFak + " / " + noSj + ")", lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_faktur"] = noFak;
        body["no_sj"] = noSj;
        body["total_hpp"] = static_cast<Json::Int64>(totalHpp);
        body["status_dok"] = "TERKIRIM";
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k200OK));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PENJUALAN_SJ", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PenjualanController::cashSales(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::SALES_CREATE_CASH, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED."));
        return;
    }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("items") || (*json)["items"].empty()) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "items wajib diisi."));
        return;
    }
    int64_t custId = json->get("customer_id", 20).asInt64(); // Default C-20 Pelanggan Tunai Ritel
    std::string tanggal = json->get("tanggal", "2026-11-26").asString();
    std::string ket = json->get("keterangan", "Penjualan tunai ritel").asString();

    auto trans = db->newTransaction();
    try {
        std::string noSo = DbJournalService::nextDocNumber(db, "tb_penjualan", "no_so", "SO-");
        std::string noFak = DbJournalService::nextDocNumber(db, "tb_penjualan", "no_faktur", "FJ-");
        std::string noBkm = DbJournalService::nextJournalProof(trans, "BKM-");

        int64_t subtotalAll = 0;
        for (const auto& it : (*json)["items"]) {
            int qty = it["qty"].asInt();
            int64_t harga = it["harga_jual"].asInt64();
            if (qty <= 0 || harga <= 0) throw std::runtime_error("Qty dan harga jual harus > 0.");
            subtotalAll += static_cast<int64_t>(qty) * harga;
        }

        auto hdrRes = trans->execSqlSync(
            "INSERT INTO tb_penjualan (no_so, no_faktur, no_sj, periode_id, partner_id, tanggal, jatuh_tempo, termin, "
            "jenis_jual, status_dok, subtotal, total_neto, sisa_piutang, keterangan, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, 'Tunai', 'TUNAI', 'LUNAS', ?, ?, 0, ?, ?)",
            noSo, noFak, "SJ-" + noSo, periode.periode_id, custId, tanggal, tanggal, subtotalAll, subtotalAll, ket, user.username
        );
        int64_t trxId = static_cast<int64_t>(hdrRes.insertId());

        std::vector<JurnalLine> lines = {
            {"1.1.1.01", "Kas dan Bank", subtotalAll, 0, "Penerimaan kas tunai " + noBkm},
            {"4.1.1.01", "Penjualan", 0, subtotalAll, "Pendapatan penjualan tunai"}
        };

        int64_t totalHpp = 0;
        for (const auto& it : (*json)["items"]) {
            int64_t skuId = it["sku_id"].asInt64();
            int qty = it["qty"].asInt();
            int64_t harga = it["harga_jual"].asInt64();
            std::string batch = it.get("batch_seri", "").asString();
            auto itemRes = trans->execSqlSync("SELECT nama_item, kode_akun_persediaan FROM tb_item WHERE sku_id = ?", skuId);
            if (itemRes.empty()) throw std::runtime_error("SKU tidak ditemukan.");
            int64_t sub = static_cast<int64_t>(qty) * harga;
            auto detRes = trans->execSqlSync(
                "INSERT INTO tb_penjualan_detail (trx_id, sku_id, kode_akun_persediaan, deskripsi, qty, harga_jual, subtotal, batch_seri, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                trxId, skuId, itemRes[0]["kode_akun_persediaan"].as<std::string>(), itemRes[0]["nama_item"].as<std::string>(),
                qty, harga, sub, batch, user.username
            );
            int64_t detId = static_cast<int64_t>(detRes.insertId());

            auto out = consumeStockAndComputeHpp(
                trans, user.role, periode.status, trxId, detId, skuId, qty, batch, tanggal, noBkm, user.username
            );
            totalHpp += out.hppTotal;
            lines.push_back({"5.1.1.01", "Harga Pokok Penjualan", out.hppTotal, 0, "HPP " + out.namaItem});
            lines.push_back({out.akunPers, "Persediaan", 0, out.hppTotal, "Keluar stok " + out.namaItem});
        }

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noBkm, "EVT_SO_TUNAI", "PENJUALAN", trxId,
            ket + " (" + noFak + ")", lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["trx_id"] = static_cast<Json::Int64>(trxId);
        body["no_faktur"] = noFak;
        body["no_bukti"] = noBkm;
        body["total_jual"] = static_cast<Json::Int64>(subtotalAll);
        body["total_hpp"] = static_cast<Json::Int64>(totalHpp);
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PENJUALAN_TUNAI", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PenjualanController::returJual(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                    int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::SALES && user.role != engine::Role::WH && user.role != engine::Role::CASHIER) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Role tidak berwenang mencatat retur penjualan."));
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("nilai_retur") || !json->isMember("nilai_hpp")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nilai_retur dan nilai_hpp wajib diisi."));
        return;
    }
    int64_t nilaiRetur = (*json)["nilai_retur"].asInt64();
    int64_t nilaiHpp = (*json)["nilai_hpp"].asInt64();
    int64_t skuId = json->get("sku_id", 6).asInt64();
    int qtyRetur = json->get("qty", 1).asInt();
    std::string tanggal = json->get("tanggal", "2026-11-26").asString();
    std::string alasan = json->get("alasan", "Retur barang dari pelanggan").asString();

    auto hdr = db->execSqlSync("SELECT partner_id, sisa_piutang, status_dok FROM tb_penjualan WHERE trx_id = ?", trxId);
    if (hdr.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Faktur penjualan tidak ditemukan.")); return; }
    int64_t sisaAr = hdr[0]["sisa_piutang"].as<int64_t>();
    if (nilaiRetur <= 0 || nilaiRetur > sisaAr) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Nilai retur tidak valid atau melebihi sisa piutang."));
        return;
    }

    auto itemRes = db->execSqlSync("SELECT kode_akun_persediaan, stok_total, nilai_total FROM tb_item WHERE sku_id = ?", skuId);
    std::string akunPers = itemRes.empty() ? "1.1.3.02" : itemRes[0]["kode_akun_persediaan"].as<std::string>();

    auto trans = db->newTransaction();
    try {
        std::string noMk = DbJournalService::nextDocNumber(db, "tb_retur", "no_bukti", "MK-");
        trans->execSqlSync(
            "INSERT INTO tb_retur (no_bukti, jenis_retur, ref_trx_id, tanggal, partner_id, sku_id, qty, nilai_retur, nilai_hpp, alasan, created_by) "
            "VALUES (?, 'JUAL', ?, ?, ?, ?, ?, ?, ?, ?, ?)",
            noMk, trxId, tanggal, hdr[0]["partner_id"].as<int64_t>(), skuId, qtyRetur, nilaiRetur, nilaiHpp, alasan, user.username
        );

        int64_t sisaBaru = sisaAr - nilaiRetur;
        std::string statusBaru = (sisaBaru == 0) ? "LUNAS" : hdr[0]["status_dok"].as<std::string>();
        trans->execSqlSync(
            "UPDATE tb_penjualan SET retur_total = retur_total + ?, total_neto = total_neto - ?, sisa_piutang = ?, status_dok = ? WHERE trx_id = ?",
            nilaiRetur, nilaiRetur, sisaBaru, statusBaru, trxId
        );

        // Kembalikan stok ke layer sumber / layer retur dengan HPP asal
        int64_t hppUnit = nilaiHpp / std::max(1, qtyRetur);
        trans->execSqlSync(
            "INSERT INTO tb_stok_layer (sku_id, tgl_masuk, qty_awal, qty_sisa, harga_pokok, batch_seri, sumber_dok, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
            skuId, tanggal, qtyRetur, qtyRetur, hppUnit, "RETUR-" + noMk, noMk, user.username
        );
        trans->execSqlSync(
            "UPDATE tb_item SET stok_total = stok_total + ?, nilai_total = nilai_total + ? WHERE sku_id = ?",
            qtyRetur, nilaiHpp, skuId
        );
        auto ir = trans->execSqlSync("SELECT stok_total, nilai_total FROM tb_item WHERE sku_id = ?", skuId);
        trans->execSqlSync(
            "INSERT INTO tb_kartu_stok_detail (sku_id, tanggal, no_bukti, jenis_mutasi, qty_masuk, qty_keluar, harga_satuan, total_nilai, saldo_qty, saldo_nilai, keterangan, created_by) "
            "VALUES (?, ?, ?, 'RETUR_JUAL', ?, 0, ?, ?, ?, ?, ?, ?)",
            skuId, tanggal, noMk, qtyRetur, hppUnit, nilaiHpp, ir[0]["stok_total"].as<int>(), ir[0]["nilai_total"].as<int64_t>(), alasan, user.username
        );

        std::vector<JurnalLine> lines = {
            {"4.1.3.01", "Retur Penjualan", nilaiRetur, 0, "Memo Kredit " + noMk},
            {"1.1.2.01", "Piutang Dagang", 0, nilaiRetur, "Pengurang piutang"},
            {akunPers, "Persediaan", nilaiHpp, 0, "Pengembalian stok barang"},
            {"5.1.1.01", "Harga Pokok Penjualan", 0, nilaiHpp, "Balik HPP barang diretur"}
        };
        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noMk, "EVT_RETUR_JUAL", "RETUR", trxId,
            "Retur Penjualan " + noMk + " - " + alasan, lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noMk;
        body["sisa_piutang"] = static_cast<Json::Int64>(sisaBaru);
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PENJUALAN_RETUR", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PenjualanController::bayarPiutang(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                       int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto periode = DbJournalService::getActivePeriode(db);
    auto json = req->getJsonObject();
    if (!json || !json->isMember("nominal_bayar")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nominal_bayar wajib diisi."));
        return;
    }

    auto hdr = db->execSqlSync(
        "SELECT trx_id, no_faktur, status_dok, termin, CAST(tanggal AS CHAR) AS tgl, "
        "CAST(jatuh_tempo AS CHAR) AS jt, sisa_piutang FROM tb_penjualan WHERE trx_id = ?",
        trxId
    );
    if (hdr.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Faktur penjualan tidak ditemukan.")); return; }

    std::string tglBayar = json->get("tanggal", "2026-11-28").asString();
    int64_t nominal = (*json)["nominal_bayar"].asInt64();

    auto res = AccountingEngine::prosesPelunasanPiutang(
        user.role,
        periode.status,
        hdr[0]["status_dok"].as<std::string>(),
        hdr[0]["termin"].as<std::string>(),
        hdr[0]["tgl"].as<std::string>(),
        hdr[0]["jt"].isNull() ? hdr[0]["tgl"].as<std::string>() : hdr[0]["jt"].as<std::string>(),
        tglBayar,
        hdr[0]["sisa_piutang"].as<int64_t>(),
        nominal
    );
    if (!res.success) {
        cb(DbJournalService::errorResponse(static_cast<drogon::HttpStatusCode>(res.http_status), res.message));
        return;
    }

    auto trans = db->newTransaction();
    try {
        std::string noBkm = DbJournalService::nextDocNumber(db, "tb_pelunasan", "no_bukti", "BKM-");
        std::string noFak = hdr[0]["no_faktur"].isNull() ? "FJ" : hdr[0]["no_faktur"].as<std::string>();

        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES (?, 'PIUTANG', ?, ?, ?, ?, ?, ?, ?, ?)",
            noBkm, trxId, tglBayar, res.pokok_bayar, res.diskon, res.denda, res.kas_diterima,
            "Pelunasan piutang " + noFak, user.username
        );
        trans->execSqlSync(
            "UPDATE tb_penjualan SET status_dok = ?, diskon_diberikan = diskon_diberikan + ?, "
            "denda_diterima = denda_diterima + ?, sisa_piutang = ? WHERE trx_id = ?",
            res.status_baru, res.diskon, res.denda, res.sisa_ar_baru, trxId
        );

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tglBayar, noBkm, res.kode_event, "PELUNASAN_PIUTANG", trxId,
            "Pelunasan piutang " + noFak + " (" + noBkm + ")", res.jurnal, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noBkm;
        body["diskon"] = static_cast<Json::Int64>(res.diskon);
        body["denda"] = static_cast<Json::Int64>(res.denda);
        body["kas_diterima"] = static_cast<Json::Int64>(res.kas_diterima);
        body["sisa_piutang"] = static_cast<Json::Int64>(res.sisa_ar_baru);
        body["status_dok"] = res.status_baru;
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PENJUALAN_BKM", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PenjualanController::hapusPiutang(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                       int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::AR_APPROVE_HAPUS, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto hdr = db->execSqlSync("SELECT no_faktur, sisa_piutang FROM tb_penjualan WHERE trx_id = ?", trxId);
    if (hdr.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Faktur tidak ditemukan.")); return; }
    int64_t sisa = hdr[0]["sisa_piutang"].as<int64_t>();
    if (sisa <= 0) { cb(DbJournalService::errorResponse(drogon::k409Conflict, "Piutang sudah 0.")); return; }

    auto json = req->getJsonObject();
    std::string tgl = json ? json->get("tanggal", "2026-11-28").asString() : "2026-11-28";

    auto trans = db->newTransaction();
    try {
        std::string noBm = DbJournalService::nextJournalProof(trans, "BM-");
        trans->execSqlSync("UPDATE tb_penjualan SET status_dok = 'LUNAS', sisa_piutang = 0 WHERE trx_id = ?", trxId);
        std::vector<JurnalLine> lines = {
            {"1.1.2.02", "Cadangan Kerugian Piutang", sisa, 0, "Penghapusan piutang tak tertagih"},
            {"1.1.2.01", "Piutang Dagang", 0, sisa, "Hapus piutang " + hdr[0]["no_faktur"].as<std::string>()}
        };
        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tgl, noBm, "EVT_HAPUS_PIUTANG", "PENJUALAN", trxId,
            "Penghapusan piutang tak tertagih (" + noBm + ")", lines, user.username
        );
        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noBm;
        body["nominal"] = static_cast<Json::Int64>(sisa);
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PenjualanController::pulihPiutang(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                       int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::ACC && user.role != engine::Role::CASHIER) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Hanya Akuntansi atau Kasir yang berwenang memulihkan piutang."));
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    int64_t nominal = json ? json->get("nominal", 0).asInt64() : 0;
    std::string tgl = json ? json->get("tanggal", "2026-11-28").asString() : "2026-11-28";
    if (nominal <= 0) { cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Nominal pemulihan wajib > 0.")); return; }

    auto trans = db->newTransaction();
    try {
        std::string noBkm = DbJournalService::nextDocNumber(db, "tb_pelunasan", "no_bukti", "BKM-");
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES (?, 'PIUTANG', ?, ?, ?, 0, 0, ?, 'Pemulihan piutang yang pernah dihapuskan', ?)",
            noBkm, trxId, tgl, nominal, nominal, user.username
        );
        std::vector<JurnalLine> lines = {
            {"1.1.2.01", "Piutang Dagang", nominal, 0, "Pemulihan kembali piutang"},
            {"1.1.2.02", "Cadangan Kerugian Piutang", 0, nominal, "Balik akun cadangan"},
            {"1.1.1.01", "Kas dan Bank", nominal, 0, "Penerimaan kas dari piutang dipulihkan"},
            {"1.1.2.01", "Piutang Dagang", 0, nominal, "Pelunasan piutang dipulihkan"}
        };
        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tgl, noBkm, "EVT_PULIH_PIUTANG", "PELUNASAN_PIUTANG", trxId,
            "Pemulihan piutang & penerimaan kas (" + noBkm + ")", lines, user.username
        );
        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noBkm;
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PenjualanController::agingPiutang(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    std::string tglLaporan = req->getParameter("tanggal");
    if (tglLaporan.empty()) tglLaporan = "2026-11-30";

    auto res = db->execSqlSync(
        "SELECT p.trx_id, COALESCE(p.no_faktur, p.no_so) AS no_faktur, c.kode_customer, c.nama_customer, "
        "CAST(p.tanggal AS CHAR) AS tgl, CAST(p.jatuh_tempo AS CHAR) AS jt, p.sisa_piutang "
        "FROM tb_penjualan p JOIN tb_customer c ON p.partner_id = c.customer_id "
        "WHERE p.sisa_piutang > 0 AND p.status_dok IN ('TERKIRIM', 'PARSIAL')"
    );

    std::vector<engine::OpenInvoice> invs;
    for (const auto& r : res) {
        invs.push_back({
            r["trx_id"].as<int64_t>(),
            r["no_faktur"].as<std::string>(),
            r["kode_customer"].as<std::string>(),
            r["nama_customer"].as<std::string>(),
            r["tgl"].as<std::string>(),
            r["jt"].as<std::string>(),
            r["sisa_piutang"].as<int64_t>()
        });
    }

    auto ag = AccountingEngine::hitungAgingPiutang(invs, tglLaporan);
    Json::Value items(Json::arrayValue);
    for (const auto& it : ag.items) {
        Json::Value o;
        o["no_faktur"] = it.no_faktur;
        o["customer"] = it.customer;
        o["tanggal"] = it.tanggal;
        o["jatuh_tempo"] = it.jatuh_tempo;
        o["hari_terlambat"] = it.hari_terlambat;
        o["kategori"] = it.kategori;
        o["sisa_piutang"] = static_cast<Json::Int64>(it.sisa_piutang);
        o["tarif_pct"] = it.tarif_pct;
        o["cadangan"] = static_cast<Json::Int64>(it.cadangan);
        items.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["tanggal_laporan"] = tglLaporan;
    body["total_belum_jt"] = static_cast<Json::Int64>(ag.total_belum_jt);
    body["total_menunggak_1_30"] = static_cast<Json::Int64>(ag.total_menunggak_1_30);
    body["total_menunggak_gt_30"] = static_cast<Json::Int64>(ag.total_menunggak_gt_30);
    body["total_piutang"] = static_cast<Json::Int64>(ag.total_piutang);
    body["cadangan_belum_jt"] = static_cast<Json::Int64>(ag.cadangan_belum_jt);
    body["cadangan_menunggak"] = static_cast<Json::Int64>(ag.cadangan_menunggak);
    body["total_cadangan"] = static_cast<Json::Int64>(ag.total_cadangan);
    body["items"] = items;
    cb(DbJournalService::jsonResponse(body));
}

void PenjualanController::kartuPiutang(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT c.customer_id, c.kode_customer, c.nama_customer, c.termin, "
        "COALESCE(SUM(p.subtotal), 0) AS total_jual, "
        "COALESCE(SUM(p.retur_total), 0) AS total_retur, "
        "COALESCE(SUM(p.diskon_diberikan), 0) AS total_diskon, "
        "COALESCE(SUM(p.sisa_piutang), 0) AS saldo_piutang "
        "FROM tb_customer c LEFT JOIN tb_penjualan p ON c.customer_id = p.partner_id AND p.jenis_jual = 'KREDIT' "
        "GROUP BY c.customer_id, c.kode_customer, c.nama_customer, c.termin "
        "HAVING total_jual > 0 OR saldo_piutang > 0 ORDER BY c.kode_customer"
    );
    Json::Value arr(Json::arrayValue);
    int64_t grand = 0;
    for (const auto& r : res) {
        Json::Value o;
        int64_t saldo = r["saldo_piutang"].as<int64_t>();
        grand += saldo;
        o["customer_id"] = static_cast<Json::Int64>(r["customer_id"].as<int64_t>());
        o["kode_customer"] = r["kode_customer"].as<std::string>();
        o["nama_customer"] = r["nama_customer"].as<std::string>();
        o["termin"] = r["termin"].as<std::string>();
        o["total_jual"] = static_cast<Json::Int64>(r["total_jual"].as<int64_t>());
        o["total_retur"] = static_cast<Json::Int64>(r["total_retur"].as<int64_t>());
        o["total_diskon"] = static_cast<Json::Int64>(r["total_diskon"].as<int64_t>());
        o["saldo_piutang"] = static_cast<Json::Int64>(saldo);
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["total_piutang_dagang"] = static_cast<Json::Int64>(grand);
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PenjualanController::oportunitasDiskon(const drogon::HttpRequestPtr& req,
                                            std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    double diskonPct = req->getParameter("diskon_pct").empty() ? 2.0 : std::stod(req->getParameter("diskon_pct"));
    int discDays = req->getParameter("discount_days").empty() ? 10 : std::stoi(req->getParameter("discount_days"));
    int netDays = req->getParameter("net_days").empty() ? 30 : std::stoi(req->getParameter("net_days"));
    double biayaModal = req->getParameter("biaya_modal").empty() ? 12.0 : std::stod(req->getParameter("biaya_modal"));

    auto r = AccountingEngine::hitungOportunitasDiskon(diskonPct, discDays, netDays, biayaModal);
    Json::Value body;
    body["ok"] = true;
    body["diskon_pct"] = r.diskon_pct;
    body["discount_days"] = r.discount_days;
    body["net_days"] = r.net_days;
    body["biaya_efektif_360_pct"] = r.biaya_efektif_360_pct;
    body["biaya_efektif_365_pct"] = r.biaya_efektif_365_pct;
    body["biaya_modal_pct"] = r.biaya_modal_pct;
    body["ambil_diskon"] = r.ambil_diskon;
    body["rekomendasi"] = r.rekomendasi;
    cb(DbJournalService::jsonResponse(body));
}

} // namespace semesta::controllers

