#include "controllers/PembelianController.hpp"
#include "engine/AccountingEngine.hpp"
#include "engine/DbJournalService.hpp"

#include <cmath>
#include <vector>

namespace semesta::controllers {

using service::DbJournalService;
using engine::AccountingEngine;
using engine::JurnalLine;
using engine::Permission;
using engine::PeriodeStatus;

static int terminNetDays(const std::string& termin) {
    if (termin.find("n/15") != std::string::npos) return 15;
    if (termin.find("n/30") != std::string::npos) return 30;
    return 0;
}

void PembelianController::listPembelian(const drogon::HttpRequestPtr& req,
                                        std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role == engine::Role::HR) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "ROLE_HR hanya berwenang pada modul penggajian."));
        return;
    }

    auto res = db->execSqlSync(
        "SELECT b.trx_id, b.no_po, b.no_faktur, b.no_lpb, CAST(b.tanggal AS CHAR) AS tgl, "
        "CAST(b.jatuh_tempo AS CHAR) AS jt, b.termin, b.jenis_beli, b.status_dok, "
        "b.subtotal, b.retur_total, b.diskon_didapat, b.denda_dibayar, b.total_neto, b.sisa_utang, "
        "b.keterangan, b.is_historical, b.created_by, "
        "COALESCE(v.kode_vendor, '-') AS kode_vendor, COALESCE(v.nama_vendor, 'Non-Vendor') AS nama_vendor "
        "FROM tb_pembelian b "
        "LEFT JOIN tb_vendor v ON b.partner_id = v.vendor_id "
        "ORDER BY b.tanggal DESC, b.trx_id DESC"
    );

    auto detRes = db->execSqlSync(
        "SELECT d.trx_id, d.sku_id, d.kode_akun_tujuan, d.deskripsi, d.qty, d.harga_satuan, d.subtotal, d.batch_seri, "
        "COALESCE(i.kode_sku, '') AS kode_sku "
        "FROM tb_pembelian_detail d LEFT JOIN tb_item i ON d.sku_id = i.sku_id"
    );

    Json::Value detMap;
    for (const auto& d : detRes) {
        std::string key = std::to_string(d["trx_id"].as<int64_t>());
        Json::Value item;
        item["sku_id"] = d["sku_id"].isNull() ? Json::Value() : Json::Value(static_cast<Json::Int64>(d["sku_id"].as<int64_t>()));
        item["kode_sku"] = d["kode_sku"].as<std::string>();
        item["kode_akun_tujuan"] = d["kode_akun_tujuan"].as<std::string>();
        item["deskripsi"] = d["deskripsi"].as<std::string>();
        item["qty"] = d["qty"].as<int>();
        item["harga_satuan"] = static_cast<Json::Int64>(d["harga_satuan"].as<int64_t>());
        item["subtotal"] = static_cast<Json::Int64>(d["subtotal"].as<int64_t>());
        item["batch_seri"] = d["batch_seri"].isNull() ? "" : d["batch_seri"].as<std::string>();
        detMap[key].append(item);
    }

    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        int64_t id = r["trx_id"].as<int64_t>();
        o["trx_id"] = static_cast<Json::Int64>(id);
        o["no_po"] = r["no_po"].as<std::string>();
        o["no_faktur"] = r["no_faktur"].isNull() ? "" : r["no_faktur"].as<std::string>();
        o["no_lpb"] = r["no_lpb"].isNull() ? "" : r["no_lpb"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["jatuh_tempo"] = r["jt"].isNull() ? "" : r["jt"].as<std::string>();
        o["termin"] = r["termin"].as<std::string>();
        o["jenis_beli"] = r["jenis_beli"].as<std::string>();
        o["status_dok"] = r["status_dok"].as<std::string>();
        o["subtotal"] = static_cast<Json::Int64>(r["subtotal"].as<int64_t>());
        o["retur_total"] = static_cast<Json::Int64>(r["retur_total"].as<int64_t>());
        o["diskon_didapat"] = static_cast<Json::Int64>(r["diskon_didapat"].as<int64_t>());
        o["denda_dibayar"] = static_cast<Json::Int64>(r["denda_dibayar"].as<int64_t>());
        o["total_neto"] = static_cast<Json::Int64>(r["total_neto"].as<int64_t>());
        o["sisa_utang"] = static_cast<Json::Int64>(r["sisa_utang"].as<int64_t>());
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        o["kode_vendor"] = r["kode_vendor"].as<std::string>();
        o["nama_vendor"] = r["nama_vendor"].as<std::string>();
        o["is_historical"] = r["is_historical"].as<int>() == 1;
        o["details"] = detMap.isMember(std::to_string(id)) ? detMap[std::to_string(id)] : Json::Value(Json::arrayValue);
        arr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PembelianController::createPo(const drogon::HttpRequestPtr& req,
                                   std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::PURCH_CREATE_READ, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode akuntansi sudah CLOSED. Pembuatan PO ditolak."));
        return;
    }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("vendor_id") || !json->isMember("items") || !(*json)["items"].isArray() || (*json)["items"].empty()) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Data PO tidak lengkap (vendor_id dan items wajib diisi)."));
        return;
    }

    int64_t vendorId = (*json)["vendor_id"].asInt64();
    std::string tanggal = json->get("tanggal", "2026-11-25").asString();
    std::string ket = json->get("keterangan", "Purchase Order barang dagangan").asString();

    auto vRes = db->execSqlSync("SELECT termin, nama_vendor FROM tb_vendor WHERE vendor_id = ?", vendorId);
    if (vRes.empty()) {
        cb(DbJournalService::errorResponse(drogon::k404NotFound, "Vendor tidak ditemukan."));
        return;
    }
    std::string termin = json->get("termin", vRes[0]["termin"].as<std::string>()).asString();
    std::string jt = AccountingEngine::addDays(tanggal, terminNetDays(termin));

    auto trans = db->newTransaction();
    try {
        std::string noPo = DbJournalService::nextDocNumber(db, "tb_pembelian", "no_po", "PO-");
        int64_t subtotalAll = 0;
        for (const auto& it : (*json)["items"]) {
            int qty = it.get("qty", 0).asInt();
            int64_t harga = it.get("harga_satuan", 0).asInt64();
            if (qty <= 0 || harga <= 0) throw std::runtime_error("Qty dan harga satuan harus > 0.");
            subtotalAll += static_cast<int64_t>(qty) * harga;
        }

        auto hdrRes = trans->execSqlSync(
            "INSERT INTO tb_pembelian (no_po, periode_id, partner_id, tanggal, jatuh_tempo, termin, "
            "jenis_beli, status_dok, subtotal, total_neto, sisa_utang, keterangan, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, 'KREDIT', 'TERBUKA', ?, ?, ?, ?, ?)",
            noPo, periode.periode_id, vendorId, tanggal, jt, termin, subtotalAll, subtotalAll, subtotalAll, ket, user.username
        );
        int64_t trxId = static_cast<int64_t>(hdrRes.insertId());

        for (const auto& it : (*json)["items"]) {
            int64_t skuId = it["sku_id"].asInt64();
            int qty = it["qty"].asInt();
            int64_t harga = it["harga_satuan"].asInt64();
            std::string batch = it.get("batch_seri", "BATCH-NEW").asString();
            auto itemRes = trans->execSqlSync("SELECT nama_item, kode_akun_persediaan FROM tb_item WHERE sku_id = ?", skuId);
            if (itemRes.empty()) throw std::runtime_error("SKU tidak ditemukan.");
            std::string akunPers = itemRes[0]["kode_akun_persediaan"].as<std::string>();
            std::string namaItem = itemRes[0]["nama_item"].as<std::string>();
            int64_t sub = static_cast<int64_t>(qty) * harga;
            trans->execSqlSync(
                "INSERT INTO tb_pembelian_detail (trx_id, sku_id, kode_akun_tujuan, deskripsi, qty, harga_satuan, subtotal, batch_seri, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                trxId, skuId, akunPers, namaItem, qty, harga, sub, batch, user.username
            );
        }

        Json::Value body;
        body["ok"] = true;
        body["trx_id"] = static_cast<Json::Int64>(trxId);
        body["no_po"] = noPo;
        body["status_dok"] = "TERBUKA";
        body["total"] = static_cast<Json::Int64>(subtotalAll);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PEMBELIAN_PO", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PembelianController::approveLpb(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                     int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::PURCH_APPROVE_LPB, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED. Verifikasi LPB ditolak."));
        return;
    }

    auto json = req->getJsonObject();
    std::string noFaktur = json ? json->get("no_faktur", "").asString() : "";
    std::string tanggalLpb = json ? json->get("tanggal", "").asString() : "";

    auto hdr = db->execSqlSync(
        "SELECT trx_id, no_po, status_dok, CAST(tanggal AS CHAR) AS tgl, subtotal "
        "FROM tb_pembelian WHERE trx_id = ?",
        trxId
    );
    if (hdr.empty()) {
        cb(DbJournalService::errorResponse(drogon::k404NotFound, "PO tidak ditemukan."));
        return;
    }
    if (hdr[0]["status_dok"].as<std::string>() != "TERBUKA") {
        cb(DbJournalService::errorResponse(drogon::k409Conflict, "PO sudah berstatus DITERIMA atau DIBAYAR."));
        return;
    }
    if (tanggalLpb.empty()) tanggalLpb = hdr[0]["tgl"].as<std::string>();
    if (noFaktur.empty()) noFaktur = "FB-" + hdr[0]["no_po"].as<std::string>();

    auto trans = db->newTransaction();
    try {
        std::string noLpb = DbJournalService::nextDocNumber(db, "tb_pembelian", "no_lpb", "LPB-");
        std::string noJurnal = DbJournalService::nextJournalProof(trans, "JB-");

        auto dets = trans->execSqlSync(
            "SELECT d.sku_id, d.kode_akun_tujuan, d.deskripsi, d.qty, d.harga_satuan, d.subtotal, d.batch_seri, i.metode_valuasi, i.stok_total, i.nilai_total "
            "FROM tb_pembelian_detail d LEFT JOIN tb_item i ON d.sku_id = i.sku_id WHERE d.trx_id = ?",
            trxId
        );

        std::vector<JurnalLine> lines;
        int64_t totalDr = 0;

        for (const auto& d : dets) {
            std::string akunPers = d["kode_akun_tujuan"].as<std::string>();
            int qty = d["qty"].as<int>();
            int64_t harga = d["harga_satuan"].as<int64_t>();
            int64_t sub = d["subtotal"].as<int64_t>();
            std::string desk = d["deskripsi"].as<std::string>();
            lines.push_back({akunPers, "Persediaan", sub, 0, "LPB " + noLpb + " - " + desk});
            totalDr += sub;

            if (!d["sku_id"].isNull()) {
                int64_t skuId = d["sku_id"].as<int64_t>();
                std::string batch = d["batch_seri"].isNull() ? noLpb : d["batch_seri"].as<std::string>();
                std::string metode = d["metode_valuasi"].as<std::string>();

                // Simpan layer stok baru
                trans->execSqlSync(
                    "INSERT INTO tb_stok_layer (sku_id, tgl_masuk, qty_awal, qty_sisa, harga_pokok, batch_seri, sumber_dok, created_by) "
                    "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                    skuId, tanggalLpb, qty, qty, harga, batch, noLpb, user.username
                );

                int stokLama = d["stok_total"].as<int>();
                int64_t nilaiLama = d["nilai_total"].as<int64_t>();
                int stokBaru = stokLama + qty;
                int64_t nilaiBaru = nilaiLama + sub;

                // Pembaruan harga rata-rata bergerak setiap pembelian (Bab 8.1.2)
                if (metode == "MOVING_AVERAGE") {
                    int64_t avgBaru = AccountingEngine::hitungMovingAvgSetelahBeli(nilaiLama, stokLama, sub, qty);
                    trans->execSqlSync(
                        "UPDATE tb_stok_layer SET harga_pokok = ? WHERE sku_id = ? AND qty_sisa > 0",
                        avgBaru, skuId
                    );
                }

                trans->execSqlSync(
                    "UPDATE tb_item SET stok_total = ?, nilai_total = ? WHERE sku_id = ?",
                    stokBaru, nilaiBaru, skuId
                );

                trans->execSqlSync(
                    "INSERT INTO tb_kartu_stok_detail (sku_id, tanggal, no_bukti, jenis_mutasi, qty_masuk, qty_keluar, "
                    "harga_satuan, total_nilai, saldo_qty, saldo_nilai, keterangan, created_by) "
                    "VALUES (?, ?, ?, 'MASUK', ?, 0, ?, ?, ?, ?, ?, ?)",
                    skuId, tanggalLpb, noLpb, qty, harga, sub, stokBaru, nilaiBaru, "Penerimaan PO " + noLpb, user.username
                );
            }
        }

        lines.push_back({"2.1.1.01", "Utang Dagang", 0, totalDr, "Utang dagang faktur " + noFaktur});

        trans->execSqlSync(
            "UPDATE tb_pembelian SET no_lpb = ?, no_faktur = ?, status_dok = 'DITERIMA' WHERE trx_id = ?",
            noLpb, noFaktur, trxId
        );

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggalLpb, noJurnal, "EVT_PO_KREDIT", "PEMBELIAN", trxId,
            "Verifikasi 3-way match (PO + " + noLpb + " + " + noFaktur + ")", lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["trx_id"] = static_cast<Json::Int64>(trxId);
        body["no_lpb"] = noLpb;
        body["no_faktur"] = noFaktur;
        body["no_jurnal"] = noJurnal;
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        body["status_dok"] = "DITERIMA";
        cb(DbJournalService::jsonResponse(body, drogon::k200OK));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PEMBELIAN_LPB", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PembelianController::returBeli(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                    int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::WH && user.role != engine::Role::PURCH) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Hanya Gudang (ROLE_WH) atau Pembelian (ROLE_PURCH) yang dapat membuat retur pembelian."));
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED."));
        return;
    }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("nilai_retur")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nilai_retur wajib diisi."));
        return;
    }
    int64_t nilaiRetur = (*json)["nilai_retur"].asInt64();
    int64_t skuId = json->get("sku_id", 0).asInt64();
    int qtyRetur = json->get("qty", 1).asInt();
    std::string tanggal = json->get("tanggal", "2026-11-26").asString();
    std::string alasan = json->get("alasan", "Barang rusak/cacat saat inspeksi").asString();

    auto hdr = db->execSqlSync(
        "SELECT trx_id, partner_id, sisa_utang, status_dok FROM tb_pembelian WHERE trx_id = ?", trxId
    );
    if (hdr.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Faktur pembelian tidak ditemukan.")); return; }
    int64_t sisaUtang = hdr[0]["sisa_utang"].as<int64_t>();
    if (nilaiRetur <= 0 || nilaiRetur > sisaUtang) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Nilai retur melebihi sisa utang atau <= 0."));
        return;
    }
    int64_t vendorId = hdr[0]["partner_id"].isNull() ? 0 : hdr[0]["partner_id"].as<int64_t>();

    std::string akunPers = "1.1.3.01";
    if (skuId > 0) {
        auto ir = db->execSqlSync("SELECT kode_akun_persediaan FROM tb_item WHERE sku_id = ?", skuId);
        if (!ir.empty()) akunPers = ir[0]["kode_akun_persediaan"].as<std::string>();
    }

    auto trans = db->newTransaction();
    try {
        std::string noMd = DbJournalService::nextDocNumber(db, "tb_retur", "no_bukti", "MD-");
        trans->execSqlSync(
            "INSERT INTO tb_retur (no_bukti, jenis_retur, ref_trx_id, tanggal, partner_id, sku_id, qty, nilai_retur, nilai_hpp, alasan, created_by) "
            "VALUES (?, 'BELI', ?, ?, ?, ?, ?, ?, ?, ?, ?)",
            noMd, trxId, tanggal, vendorId, (skuId > 0 ? skuId : 1), qtyRetur, nilaiRetur, nilaiRetur, alasan, user.username
        );

        int64_t sisaBaru = sisaUtang - nilaiRetur;
        std::string statusBaru = (sisaBaru == 0) ? "DIBAYAR" : hdr[0]["status_dok"].as<std::string>();
        trans->execSqlSync(
            "UPDATE tb_pembelian SET retur_total = retur_total + ?, total_neto = total_neto - ?, sisa_utang = ?, status_dok = ? WHERE trx_id = ?",
            nilaiRetur, nilaiRetur, sisaBaru, statusBaru, trxId
        );

        if (skuId > 0 && qtyRetur > 0) {
            trans->execSqlSync(
                "UPDATE tb_item SET stok_total = GREATEST(0, stok_total - ?), nilai_total = GREATEST(0, nilai_total - ?) WHERE sku_id = ?",
                qtyRetur, nilaiRetur, skuId
            );
            auto ir = trans->execSqlSync("SELECT stok_total, nilai_total FROM tb_item WHERE sku_id = ?", skuId);
            trans->execSqlSync(
                "INSERT INTO tb_kartu_stok_detail (sku_id, tanggal, no_bukti, jenis_mutasi, qty_masuk, qty_keluar, harga_satuan, total_nilai, saldo_qty, saldo_nilai, keterangan, created_by) "
                "VALUES (?, ?, ?, 'RETUR_BELI', 0, ?, ?, ?, ?, ?, ?, ?)",
                skuId, tanggal, noMd, qtyRetur, nilaiRetur / std::max(1, qtyRetur), nilaiRetur,
                ir[0]["stok_total"].as<int>(), ir[0]["nilai_total"].as<int64_t>(), alasan, user.username
            );
            DbJournalService::checkAndCreateRopSpp(trans, skuId, user.username);
        }

        std::vector<JurnalLine> lines = {
            {"2.1.1.01", "Utang Dagang", nilaiRetur, 0, "Memo Debit " + noMd},
            {akunPers, "Persediaan", 0, nilaiRetur, "Pengurang nilai persediaan retur beli"}
        };
        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noMd, "EVT_RETUR_BELI", "RETUR", trxId,
            "Retur Pembelian " + noMd + " - " + alasan, lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noMd;
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        body["sisa_utang"] = static_cast<Json::Int64>(sisaBaru);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PEMBELIAN_RETUR", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PembelianController::bayarUtang(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                     int64_t trxId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::PURCH_EXECUTE_BKK, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);

    auto json = req->getJsonObject();
    if (!json || !json->isMember("nominal_bayar")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nominal_bayar wajib diisi."));
        return;
    }

    auto hdr = db->execSqlSync(
        "SELECT b.trx_id, b.no_po, b.status_dok, b.termin, CAST(b.tanggal AS CHAR) AS tgl, "
        "CAST(b.jatuh_tempo AS CHAR) AS jt, b.sisa_utang, "
        "COALESCE((SELECT d.kode_akun_tujuan FROM tb_pembelian_detail d WHERE d.trx_id = b.trx_id LIMIT 1), '1.1.3.01') AS akun_pers "
        "FROM tb_pembelian b WHERE b.trx_id = ?",
        trxId
    );
    if (hdr.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Faktur pembelian tidak ditemukan.")); return; }

    std::string tglBayar = json->get("tanggal", "2026-11-28").asString();
    int64_t nominal = (*json)["nominal_bayar"].asInt64();
    int64_t dendaManual = json->get("denda_kontrak", 0).asInt64();

    auto res = AccountingEngine::prosesPelunasanUtang(
        user.role,
        periode.status,
        hdr[0]["status_dok"].as<std::string>(),
        hdr[0]["termin"].as<std::string>(),
        hdr[0]["tgl"].as<std::string>(),
        hdr[0]["jt"].isNull() ? hdr[0]["tgl"].as<std::string>() : hdr[0]["jt"].as<std::string>(),
        tglBayar,
        hdr[0]["sisa_utang"].as<int64_t>(),
        nominal,
        dendaManual,
        hdr[0]["akun_pers"].as<std::string>()
    );

    if (!res.success) {
        cb(DbJournalService::errorResponse(static_cast<drogon::HttpStatusCode>(res.http_status), res.message));
        return;
    }

    auto trans = db->newTransaction();
    try {
        std::string noBkk = DbJournalService::nextDocNumber(db, "tb_pelunasan", "no_bukti", "BKK-");
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES (?, 'UTANG', ?, ?, ?, ?, ?, ?, ?, ?)",
            noBkk, trxId, tglBayar, res.pokok_bayar, res.diskon, res.denda, res.kas_dibayar,
            "Pelunasan utang " + hdr[0]["no_po"].as<std::string>(), user.username
        );
        trans->execSqlSync(
            "UPDATE tb_pembelian SET status_dok = ?, diskon_didapat = diskon_didapat + ?, "
            "denda_dibayar = denda_dibayar + ?, sisa_utang = ? WHERE trx_id = ?",
            res.status_baru, res.diskon, res.denda, res.sisa_ap_baru, trxId
        );

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tglBayar, noBkk, res.kode_event, "PELUNASAN_UTANG", trxId,
            "Pelunasan utang " + hdr[0]["no_po"].as<std::string>() + " (" + noBkk + ")", res.jurnal, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noBkk;
        body["diskon"] = static_cast<Json::Int64>(res.diskon);
        body["denda"] = static_cast<Json::Int64>(res.denda);
        body["kas_dibayar"] = static_cast<Json::Int64>(res.kas_dibayar);
        body["sisa_utang"] = static_cast<Json::Int64>(res.sisa_ap_baru);
        body["status_dok"] = res.status_baru;
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PEMBELIAN_BKK", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PembelianController::beliTunai(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::PURCH && user.role != engine::Role::CASHIER) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Hanya Admin Pembelian atau Kasir yang dapat melakukan pembelian tunai."));
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED."));
        return;
    }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("vendor_id") || !json->isMember("items") || (*json)["items"].empty()) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "vendor_id dan items wajib diisi."));
        return;
    }
    int64_t vendorId = (*json)["vendor_id"].asInt64();
    std::string tanggal = json->get("tanggal", "2026-11-25").asString();
    std::string ket = json->get("keterangan", "Pembelian tunai seketika").asString();

    auto vRes = db->execSqlSync("SELECT termin FROM tb_vendor WHERE vendor_id = ?", vendorId);
    if (vRes.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Vendor tidak ditemukan.")); return; }
    std::string termin = vRes[0]["termin"].as<std::string>();

    auto paramRes = db->execSqlSync("SELECT diskon_tunai_p16_18_aktif FROM tb_parameter_periode WHERE periode_id = ?", periode.periode_id);
    bool diskonTunaiAktif = (!paramRes.empty() && paramRes[0]["diskon_tunai_p16_18_aktif"].as<int>() == 1);

    std::string warning;
    bool applyDiskon = false;
    if (termin.find("2/10") != std::string::npos) {
        if (!diskonTunaiAktif) {
            warning = "Peringatan Kebijakan (Bab 10.8): Pembelian tunai seketika pada vendor termin 2/10 tidak mendapat diskon 2/10 (opsi dapat diaktifkan oleh Bagian Akuntansi di Pengaturan).";
        } else {
            applyDiskon = true;
        }
    }

    auto trans = db->newTransaction();
    try {
        std::string noPo = DbJournalService::nextDocNumber(db, "tb_pembelian", "no_po", "PO-");
        std::string noBkk = DbJournalService::nextJournalProof(trans, "JB-");

        int64_t subtotalAll = 0;
        for (const auto& it : (*json)["items"]) {
            subtotalAll += static_cast<int64_t>(it["qty"].asInt()) * it["harga_satuan"].asInt64();
        }
        int64_t diskon = applyDiskon ? static_cast<int64_t>(std::llround(0.02 * static_cast<double>(subtotalAll))) : 0;
        int64_t kasKeluar = subtotalAll - diskon;

        auto hdrRes = trans->execSqlSync(
            "INSERT INTO tb_pembelian (no_po, no_faktur, no_lpb, periode_id, partner_id, tanggal, jatuh_tempo, termin, "
            "jenis_beli, status_dok, subtotal, diskon_didapat, total_neto, sisa_utang, keterangan, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 'TUNAI', 'DIBAYAR', ?, ?, ?, 0, ?, ?)",
            noPo, noBkk, "LPB-" + noPo, periode.periode_id, vendorId, tanggal, tanggal, termin,
            subtotalAll, diskon, kasKeluar, ket, user.username
        );
        int64_t trxId = static_cast<int64_t>(hdrRes.insertId());

        std::vector<JurnalLine> lines;
        for (const auto& it : (*json)["items"]) {
            int64_t skuId = it["sku_id"].asInt64();
            int qty = it["qty"].asInt();
            int64_t harga = it["harga_satuan"].asInt64();
            int64_t sub = static_cast<int64_t>(qty) * harga;
            int64_t itemDiskon = applyDiskon ? static_cast<int64_t>(std::llround(0.02 * static_cast<double>(sub))) : 0;
            int64_t netSub = sub - itemDiskon;
            std::string batch = it.get("batch_seri", noPo).asString();

            auto itemRes = trans->execSqlSync("SELECT nama_item, kode_akun_persediaan, metode_valuasi, stok_total, nilai_total FROM tb_item WHERE sku_id = ?", skuId);
            if (itemRes.empty()) throw std::runtime_error("SKU tidak ditemukan.");
            std::string akunPers = itemRes[0]["kode_akun_persediaan"].as<std::string>();
            std::string metode = itemRes[0]["metode_valuasi"].as<std::string>();
            std::string namaItem = itemRes[0]["nama_item"].as<std::string>();

            trans->execSqlSync(
                "INSERT INTO tb_pembelian_detail (trx_id, sku_id, kode_akun_tujuan, deskripsi, qty, harga_satuan, subtotal, batch_seri, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
                trxId, skuId, akunPers, namaItem, qty, harga, netSub, batch, user.username
            );
            int64_t unitCostNet = netSub / std::max(1, qty);
            trans->execSqlSync(
                "INSERT INTO tb_stok_layer (sku_id, tgl_masuk, qty_awal, qty_sisa, harga_pokok, batch_seri, sumber_dok, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
                skuId, tanggal, qty, qty, unitCostNet, batch, noPo, user.username
            );

            int stokLama = itemRes[0]["stok_total"].as<int>();
            int64_t nilaiLama = itemRes[0]["nilai_total"].as<int64_t>();
            int stokBaru = stokLama + qty;
            int64_t nilaiBaru = nilaiLama + netSub;
            if (metode == "MOVING_AVERAGE") {
                int64_t avgBaru = AccountingEngine::hitungMovingAvgSetelahBeli(nilaiLama, stokLama, netSub, qty);
                trans->execSqlSync("UPDATE tb_stok_layer SET harga_pokok = ? WHERE sku_id = ? AND qty_sisa > 0", avgBaru, skuId);
            }
            trans->execSqlSync("UPDATE tb_item SET stok_total = ?, nilai_total = ? WHERE sku_id = ?", stokBaru, nilaiBaru, skuId);
            trans->execSqlSync(
                "INSERT INTO tb_kartu_stok_detail (sku_id, tanggal, no_bukti, jenis_mutasi, qty_masuk, qty_keluar, harga_satuan, total_nilai, saldo_qty, saldo_nilai, keterangan, created_by) "
                "VALUES (?, ?, ?, 'MASUK', ?, 0, ?, ?, ?, ?, ?, ?)",
                skuId, tanggal, noPo, qty, unitCostNet, netSub, stokBaru, nilaiBaru, ket, user.username
            );

            lines.push_back({akunPers, "Persediaan", netSub, 0, namaItem});
        }
        lines.push_back({"1.1.1.01", "Kas dan Bank", 0, kasKeluar, "Pembayaran tunai seketika"});

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noBkk, "EVT_PO_TUNAI", "PEMBELIAN", trxId,
            ket + " (" + noPo + ")", lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_po"] = noPo;
        body["no_bukti"] = noBkk;
        body["kas_keluar"] = static_cast<Json::Int64>(kasKeluar);
        body["diskon"] = static_cast<Json::Int64>(diskon);
        body["warning"] = warning;
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "PEMBELIAN_TUNAI", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PembelianController::beliAset(const drogon::HttpRequestPtr& req,
                                   std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::PURCH && user.role != engine::Role::ACC) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Hanya Pembelian atau Akuntansi yang berwenang mencatat pengadaan aset/overhaul."));
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("kode_akun_aset") || !json->isMember("nominal") || !json->isMember("nama_aset")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "kode_akun_aset, nama_aset, dan nominal wajib diisi."));
        return;
    }

    std::string kodeAkun = (*json)["kode_akun_aset"].asString();
    std::string namaAset = (*json)["nama_aset"].asString();
    std::string kelompok = json->get("kelompok", "PERALATAN").asString();
    std::string metode = json->get("metode_penyusutan", "JAM_PEMAKAIAN").asString();
    std::string tanggal = json->get("tanggal", "2026-11-25").asString();
    int64_t nominal = (*json)["nominal"].asInt64();
    int64_t kreditBank = json->get("kredit_bank", 0).asInt64();
    int64_t kasBayar = nominal - kreditBank;
    if (nominal <= 0 || kasBayar < 0) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Nominal tidak valid."));
        return;
    }

    auto trans = db->newTransaction();
    try {
        std::string noBkk = DbJournalService::nextJournalProof(trans, "BKK-");
        std::string kodeAset = DbJournalService::nextDocNumber(db, "tb_aset_tetap", "kode_aset", "AST-");

        trans->execSqlSync(
            "INSERT INTO tb_aset_tetap (kode_aset, nama_aset, kelompok, kode_akun_aset, tgl_perolehan, harga_perolehan, metode_penyusutan, status_aset, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, 'AKTIF', ?)",
            kodeAset, namaAset, kelompok, kodeAkun, tanggal, nominal, metode, user.username
        );

        std::vector<JurnalLine> lines = {{kodeAkun, namaAset, nominal, 0, "Pengadaan / kapitalisasi " + namaAset}};
        if (kasBayar > 0) lines.push_back({"1.1.1.01", "Kas dan Bank", 0, kasBayar, "Pembayaran kas"});
        if (kreditBank > 0) lines.push_back({"2.2.1.01", "Utang Bank", 0, kreditBank, "Kredit investasi bank"});

        int64_t jurnalId = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noBkk, "EVT_BELI_ASET", "PEMBELIAN_ASET", 0,
            "Pengadaan Aset: " + namaAset, lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["kode_aset"] = kodeAset;
        body["no_bukti"] = noBkk;
        body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "BELI_ASET", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PembelianController::listKasKecil(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT kas_kecil_id, no_bukti, CAST(tanggal AS CHAR) AS tgl, jenis, kode_akun_beban, nominal, keterangan, status_isi_ulang "
        "FROM tb_kas_kecil ORDER BY tanggal DESC, kas_kecil_id DESC"
    );
    int64_t danaTetap = 5000000;
    int64_t belumDiisi = 0;
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        std::string jenis = r["jenis"].as<std::string>();
        std::string st = r["status_isi_ulang"].as<std::string>();
        int64_t nom = r["nominal"].as<int64_t>();
        if (jenis == "PENGELUARAN" && st == "TERBUKA") belumDiisi += nom;
        o["kas_kecil_id"] = static_cast<Json::Int64>(r["kas_kecil_id"].as<int64_t>());
        o["no_bukti"] = r["no_bukti"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["jenis"] = jenis;
        o["kode_akun_beban"] = r["kode_akun_beban"].isNull() ? "" : r["kode_akun_beban"].as<std::string>();
        o["nominal"] = static_cast<Json::Int64>(nom);
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        o["status_isi_ulang"] = st;
        arr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["dana_tetap"] = static_cast<Json::Int64>(danaTetap);
    body["saldo_tersedia"] = static_cast<Json::Int64>(danaTetap - belumDiisi);
    body["belum_diisi_ulang"] = static_cast<Json::Int64>(belumDiisi);
    body["perlu_isi_ulang"] = (danaTetap - belumDiisi) < 1000000;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PembelianController::postKasKecil(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::PURCH_EXECUTE_BKK, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("jenis")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "jenis wajib diisi (PENGELUARAN / PENGISIAN_KEMBALI)."));
        return;
    }
    std::string jenis = (*json)["jenis"].asString();
    std::string tanggal = json->get("tanggal", "2026-11-28").asString();
    std::string ket = json->get("keterangan", "Transaksi Kas Kecil Imprest").asString();

    auto trans = db->newTransaction();
    try {
        if (jenis == "PENGELUARAN") {
            int64_t nominal = (*json)["nominal"].asInt64();
            std::string akunBeban = json->get("kode_akun_beban", "6.1.5.01").asString();
            if (nominal <= 0 || nominal > 750000) {
                throw std::runtime_error("Pengeluaran Kas Kecil maksimal Rp 750.000 per transaksi. Di atas Rp 750.000 wajib via transfer Kas & Bank (BKK).");
            }
            std::string noBukti = DbJournalService::nextDocNumber(db, "tb_kas_kecil", "no_bukti", "KK-");
            trans->execSqlSync(
                "INSERT INTO tb_kas_kecil (no_bukti, tanggal, jenis, kode_akun_beban, nominal, keterangan, status_isi_ulang, created_by) "
                "VALUES (?, ?, 'PENGELUARAN', ?, ?, ?, 'TERBUKA', ?)",
                noBukti, tanggal, akunBeban, nominal, ket, user.username
            );
            Json::Value body;
            body["ok"] = true;
            body["no_bukti"] = noBukti;
            body["message"] = "Pengeluaran Kas Kecil dicatat (sistem Imprest: jurnal beban dicatat saat pengisian kembali).";
            cb(DbJournalService::jsonResponse(body, drogon::k201Created));
        } else if (jenis == "PENGISIAN_KEMBALI") {
            auto openRes = trans->execSqlSync(
                "SELECT kode_akun_beban, SUM(nominal) AS tot FROM tb_kas_kecil "
                "WHERE jenis = 'PENGELUARAN' AND status_isi_ulang = 'TERBUKA' GROUP BY kode_akun_beban"
            );
            if (openRes.empty()) throw std::runtime_error("Tidak ada pengeluaran kas kecil yang perlu diisi ulang.");
            std::vector<JurnalLine> lines;
            int64_t totalIsi = 0;
            for (const auto& r : openRes) {
                std::string ak = r["kode_akun_beban"].isNull() ? "6.1.5.01" : r["kode_akun_beban"].as<std::string>();
                int64_t nom = r["tot"].as<int64_t>();
                lines.push_back({ak, "Beban Kas Kecil", nom, 0, "Pertanggungjawaban kas kecil"});
                totalIsi += nom;
            }
            lines.push_back({"1.1.1.01", "Kas dan Bank", 0, totalIsi, "Pengisian kembali kas kecil Imprest"});

            std::string noBkk = DbJournalService::nextJournalProof(trans, "BKK-");
            trans->execSqlSync(
                "UPDATE tb_kas_kecil SET status_isi_ulang = 'DIISI_ULANG' WHERE jenis = 'PENGELUARAN' AND status_isi_ulang = 'TERBUKA'"
            );
            trans->execSqlSync(
                "INSERT INTO tb_kas_kecil (no_bukti, tanggal, jenis, nominal, keterangan, status_isi_ulang, created_by) "
                "VALUES (?, ?, 'PENGISIAN_KEMBALI', ?, ?, 'DIISI_ULANG', ?)",
                noBkk, tanggal, totalIsi, ket, user.username
            );
            int64_t jurnalId = DbJournalService::postJournalInTx(
                trans, periode.periode_id, tanggal, noBkk, "EVT_KK_ISI_ULANG", "KAS_KECIL", 0,
                "Pengisian kembali dana Kas Kecil Imprest (" + noBkk + ")", lines, user.username
            );
            Json::Value body;
            body["ok"] = true;
            body["no_bukti"] = noBkk;
            body["total_isi_ulang"] = static_cast<Json::Int64>(totalIsi);
            body["jurnal_id"] = static_cast<Json::Int64>(jurnalId);
            cb(DbJournalService::jsonResponse(body, drogon::k201Created));
        } else {
            throw std::runtime_error("Jenis transaksi kas kecil tidak dikenal.");
        }
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PembelianController::kartuUtang(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT v.vendor_id, v.kode_vendor, v.nama_vendor, v.termin, "
        "COALESCE(SUM(b.subtotal), 0) AS total_beli, "
        "COALESCE(SUM(b.retur_total), 0) AS total_retur, "
        "COALESCE(SUM(b.subtotal - b.retur_total - b.sisa_utang), 0) AS total_bayar, "
        "COALESCE(SUM(b.sisa_utang), 0) AS saldo_utang "
        "FROM tb_vendor v LEFT JOIN tb_pembelian b ON v.vendor_id = b.partner_id AND b.jenis_beli = 'KREDIT' "
        "GROUP BY v.vendor_id, v.kode_vendor, v.nama_vendor, v.termin "
        "HAVING total_beli > 0 OR saldo_utang > 0 "
        "ORDER BY v.kode_vendor"
    );
    Json::Value arr(Json::arrayValue);
    int64_t grandTotal = 0;
    for (const auto& r : res) {
        Json::Value o;
        int64_t saldo = r["saldo_utang"].as<int64_t>();
        grandTotal += saldo;
        o["vendor_id"] = static_cast<Json::Int64>(r["vendor_id"].as<int64_t>());
        o["kode_vendor"] = r["kode_vendor"].as<std::string>();
        o["nama_vendor"] = r["nama_vendor"].as<std::string>();
        o["termin"] = r["termin"].as<std::string>();
        o["total_beli"] = static_cast<Json::Int64>(r["total_beli"].as<int64_t>());
        o["total_retur"] = static_cast<Json::Int64>(r["total_retur"].as<int64_t>());
        o["total_bayar"] = static_cast<Json::Int64>(r["total_bayar"].as<int64_t>());
        o["saldo_utang"] = static_cast<Json::Int64>(saldo);
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["total_utang_dagang"] = static_cast<Json::Int64>(grandTotal);
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PembelianController::listSpp(const drogon::HttpRequestPtr& req,
                                  std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT s.spp_id, s.no_spp, s.sku_id, i.kode_sku, i.nama_item, s.stok_saat_ini, s.rop, s.qty_rekomendasi, s.status_spp, CAST(s.created_at AS CHAR) AS tgl "
        "FROM tb_spp_draft s JOIN tb_item i ON s.sku_id = i.sku_id ORDER BY s.spp_id DESC"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["spp_id"] = static_cast<Json::Int64>(r["spp_id"].as<int64_t>());
        o["no_spp"] = r["no_spp"].as<std::string>();
        o["sku_id"] = static_cast<Json::Int64>(r["sku_id"].as<int64_t>());
        o["kode_sku"] = r["kode_sku"].as<std::string>();
        o["nama_item"] = r["nama_item"].as<std::string>();
        o["stok_saat_ini"] = r["stok_saat_ini"].as<int>();
        o["rop"] = r["rop"].as<int>();
        o["qty_rekomendasi"] = r["qty_rekomendasi"].as<int>();
        o["status_spp"] = r["status_spp"].as<std::string>();
        o["created_at"] = r["tgl"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

} // namespace semesta::controllers

