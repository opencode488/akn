#include "controllers/PersediaanController.hpp"
#include "engine/AccountingEngine.hpp"
#include "engine/DbJournalService.hpp"

#include <stdexcept>

namespace semesta::controllers {

using service::DbJournalService;
using engine::JurnalLine;
using engine::Permission;
using engine::PeriodeStatus;

void PersediaanController::kartuStok(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    std::string skuParam = req->getParameter("sku_id");
    int64_t skuId = skuParam.empty() ? 0 : std::stoll(skuParam);

    drogon::orm::Result kartuRes = (skuId > 0)
        ? db->execSqlSync(
            "SELECT k.kartu_id, k.sku_id, i.kode_sku, i.nama_item, CAST(k.tanggal AS CHAR) AS tgl, k.no_bukti, "
            "k.jenis_mutasi, k.qty_masuk, k.qty_keluar, k.harga_satuan, k.total_nilai, k.saldo_qty, k.saldo_nilai, k.keterangan "
            "FROM tb_kartu_stok_detail k JOIN tb_item i ON k.sku_id = i.sku_id WHERE k.sku_id = ? ORDER BY k.tanggal ASC, k.kartu_id ASC",
            skuId)
        : db->execSqlSync(
            "SELECT k.kartu_id, k.sku_id, i.kode_sku, i.nama_item, CAST(k.tanggal AS CHAR) AS tgl, k.no_bukti, "
            "k.jenis_mutasi, k.qty_masuk, k.qty_keluar, k.harga_satuan, k.total_nilai, k.saldo_qty, k.saldo_nilai, k.keterangan "
            "FROM tb_kartu_stok_detail k JOIN tb_item i ON k.sku_id = i.sku_id ORDER BY k.tanggal DESC, k.kartu_id DESC LIMIT 200"
        );

    drogon::orm::Result layerRes = (skuId > 0)
        ? db->execSqlSync(
            "SELECT l.layer_id, l.sku_id, i.kode_sku, CAST(l.tgl_masuk AS CHAR) AS tgl, l.qty_awal, l.qty_sisa, l.harga_pokok, l.batch_seri, l.sumber_dok "
            "FROM tb_stok_layer l JOIN tb_item i ON l.sku_id = i.sku_id WHERE l.sku_id = ? AND l.qty_sisa > 0 ORDER BY l.tgl_masuk ASC, l.layer_id ASC",
            skuId)
        : db->execSqlSync(
            "SELECT l.layer_id, l.sku_id, i.kode_sku, CAST(l.tgl_masuk AS CHAR) AS tgl, l.qty_awal, l.qty_sisa, l.harga_pokok, l.batch_seri, l.sumber_dok "
            "FROM tb_stok_layer l JOIN tb_item i ON l.sku_id = i.sku_id WHERE l.qty_sisa > 0 ORDER BY l.sku_id ASC, l.tgl_masuk ASC, l.layer_id ASC"
        );

    Json::Value mutasi(Json::arrayValue);
    for (const auto& r : kartuRes) {
        Json::Value o;
        o["kartu_id"] = static_cast<Json::Int64>(r["kartu_id"].as<int64_t>());
        o["sku_id"] = static_cast<Json::Int64>(r["sku_id"].as<int64_t>());
        o["kode_sku"] = r["kode_sku"].as<std::string>();
        o["nama_item"] = r["nama_item"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["no_bukti"] = r["no_bukti"].as<std::string>();
        o["jenis_mutasi"] = r["jenis_mutasi"].as<std::string>();
        o["qty_masuk"] = r["qty_masuk"].as<int>();
        o["qty_keluar"] = r["qty_keluar"].as<int>();
        o["harga_satuan"] = static_cast<Json::Int64>(r["harga_satuan"].as<int64_t>());
        o["total_nilai"] = static_cast<Json::Int64>(r["total_nilai"].as<int64_t>());
        o["saldo_qty"] = r["saldo_qty"].as<int>();
        o["saldo_nilai"] = static_cast<Json::Int64>(r["saldo_nilai"].as<int64_t>());
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        mutasi.append(o);
    }

    Json::Value layers(Json::arrayValue);
    for (const auto& r : layerRes) {
        Json::Value o;
        o["layer_id"] = static_cast<Json::Int64>(r["layer_id"].as<int64_t>());
        o["sku_id"] = static_cast<Json::Int64>(r["sku_id"].as<int64_t>());
        o["kode_sku"] = r["kode_sku"].as<std::string>();
        o["tgl_masuk"] = r["tgl"].as<std::string>();
        o["qty_awal"] = r["qty_awal"].as<int>();
        o["qty_sisa"] = r["qty_sisa"].as<int>();
        o["harga_pokok"] = static_cast<Json::Int64>(r["harga_pokok"].as<int64_t>());
        o["batch_seri"] = r["batch_seri"].isNull() ? "" : r["batch_seri"].as<std::string>();
        o["sumber_dok"] = r["sumber_dok"].isNull() ? "" : r["sumber_dok"].as<std::string>();
        layers.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["mutasi"] = mutasi;
    body["layers"] = layers;
    cb(DbJournalService::jsonResponse(body));
}

void PersediaanController::listSpk(const drogon::HttpRequestPtr& req,
                                   std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT prod_id, no_spk, no_spb, CAST(tanggal AS CHAR) AS tgl, jenis, nama_pelanggan, deskripsi, nilai_jasa, nilai_bahan, status_spk "
        "FROM tb_produksi_reparasi ORDER BY tanggal DESC, prod_id DESC"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["prod_id"] = static_cast<Json::Int64>(r["prod_id"].as<int64_t>());
        o["no_spk"] = r["no_spk"].as<std::string>();
        o["no_spb"] = r["no_spb"].isNull() ? "" : r["no_spb"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["jenis"] = r["jenis"].as<std::string>();
        o["nama_pelanggan"] = r["nama_pelanggan"].isNull() ? "" : r["nama_pelanggan"].as<std::string>();
        o["deskripsi"] = r["deskripsi"].as<std::string>();
        o["nilai_jasa"] = static_cast<Json::Int64>(r["nilai_jasa"].as<int64_t>());
        o["nilai_bahan"] = static_cast<Json::Int64>(r["nilai_bahan"].as<int64_t>());
        o["status_spk"] = r["status_spk"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PersediaanController::createSpk(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::STOCK_CREATE_SPK, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("deskripsi") || !json->isMember("nilai_jasa")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "deskripsi dan nilai_jasa wajib diisi."));
        return;
    }
    std::string tanggal = json->get("tanggal", "2026-11-26").asString();
    std::string pelanggan = json->get("nama_pelanggan", "Pelanggan Reparasi & Bordir").asString();
    std::string desk = (*json)["deskripsi"].asString();
    int64_t nilaiJasa = (*json)["nilai_jasa"].asInt64();
    if (nilaiJasa <= 0) { cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nilai_jasa harus > 0.")); return; }

    std::string noSpk = DbJournalService::nextDocNumber(db, "tb_produksi_reparasi", "no_spk", "SPK-");
    auto r = db->execSqlSync(
        "INSERT INTO tb_produksi_reparasi (no_spk, tanggal, jenis, nama_pelanggan, deskripsi, nilai_jasa, status_spk, created_by) "
        "VALUES (?, ?, 'SPK_JASA', ?, ?, ?, 'PROSES', ?)",
        noSpk, tanggal, pelanggan, desk, nilaiJasa, user.username
    );
    Json::Value body;
    body["ok"] = true;
    body["prod_id"] = static_cast<Json::Int64>(r.insertId());
    body["no_spk"] = noSpk;
    body["status_spk"] = "PROSES";
    cb(DbJournalService::jsonResponse(body, drogon::k201Created));
}

void PersediaanController::selesaiSpk(const drogon::HttpRequestPtr& req,
                                      std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                      int64_t prodId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::STOCK_UPDATE_OPNAME, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto spk = db->execSqlSync("SELECT no_spk, deskripsi, nilai_jasa, status_spk FROM tb_produksi_reparasi WHERE prod_id = ?", prodId);
    if (spk.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "SPK tidak ditemukan.")); return; }
    if (spk[0]["status_spk"].as<std::string>() == "SELESAI") {
        cb(DbJournalService::errorResponse(drogon::k409Conflict, "SPK sudah selesai."));
        return;
    }

    auto json = req->getJsonObject();
    std::string tgl = json ? json->get("tanggal", "2026-11-27").asString() : "2026-11-27";
    int64_t nilai = spk[0]["nilai_jasa"].as<int64_t>();
    std::string noSpk = spk[0]["no_spk"].as<std::string>();

    auto trans = db->newTransaction();
    try {
        std::string noBkm = DbJournalService::nextJournalProof(trans, "BKM-");
        trans->execSqlSync("UPDATE tb_produksi_reparasi SET status_spk = 'SELESAI' WHERE prod_id = ?", prodId);
        std::vector<JurnalLine> lines = {
            {"1.1.1.01", "Kas dan Bank", nilai, 0, "Penerimaan jasa " + noSpk},
            {"4.1.2.01", "Pendapatan Jasa Reparasi & Bordir", 0, nilai, spk[0]["deskripsi"].as<std::string>()}
        };
        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tgl, noBkm, "EVT_JASA_REPARASI", "PRODUKSI", prodId,
            "Penyelesaian " + noSpk + " (" + noBkm + ")", lines, user.username
        );
        Json::Value body;
        body["ok"] = true;
        body["no_spk"] = noSpk;
        body["no_bukti"] = noBkm;
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PersediaanController::createSpb(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::STOCK_UPDATE_OPNAME, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("nilai_bahan")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nilai_bahan wajib diisi."));
        return;
    }
    int64_t nilai = (*json)["nilai_bahan"].asInt64();
    std::string tanggal = json->get("tanggal", "2026-11-26").asString();
    std::string desk = json->get("deskripsi", "Pemakaian bahan sol, lem, dan benang bordir").asString();
    if (nilai <= 0) { cb(DbJournalService::errorResponse(drogon::k400BadRequest, "nilai_bahan harus > 0.")); return; }

    auto trans = db->newTransaction();
    try {
        std::string noSpb = DbJournalService::nextDocNumber(db, "tb_produksi_reparasi", "no_spb", "SPB-");
        auto r = trans->execSqlSync(
            "INSERT INTO tb_produksi_reparasi (no_spk, no_spb, tanggal, jenis, nama_pelanggan, deskripsi, nilai_jasa, nilai_bahan, status_spk, created_by) "
            "VALUES (?, ?, ?, 'SPB_BAHAN', 'Internal Bengkel', ?, 0, ?, 'SELESAI', ?)",
            "SPK-" + noSpb, noSpb, tanggal, desk, nilai, user.username
        );
        std::vector<JurnalLine> lines = {
            {"6.1.5.01", "Beban Perlengkapan", nilai, 0, "SPB " + noSpb},
            {"1.1.4.01", "Perlengkapan Toko & Reparasi", 0, nilai, desk}
        };
        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noSpb, "EVT_SPB_BAHAN", "PRODUKSI", static_cast<int64_t>(r.insertId()),
            "Pemakaian bahan reparasi (" + noSpb + ")", lines, user.username
        );
        Json::Value body;
        body["ok"] = true;
        body["no_spb"] = noSpb;
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PersediaanController::listOpname(const drogon::HttpRequestPtr& req,
                                      std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT o.opname_id, o.no_opname, CAST(o.tanggal AS CHAR) AS tgl, o.sku_id, COALESCE(i.kode_sku, 'KELOMPOK') AS kode_sku, "
        "o.kode_akun_persediaan, o.qty_sistem, o.qty_fisik, o.selisih_qty, o.selisih_nilai, o.status_opname, o.approved_by, o.keterangan "
        "FROM tb_stock_opname o LEFT JOIN tb_item i ON o.sku_id = i.sku_id ORDER BY o.opname_id DESC"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["opname_id"] = static_cast<Json::Int64>(r["opname_id"].as<int64_t>());
        o["no_opname"] = r["no_opname"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["kode_sku"] = r["kode_sku"].as<std::string>();
        o["kode_akun_persediaan"] = r["kode_akun_persediaan"].as<std::string>();
        o["qty_sistem"] = r["qty_sistem"].as<int>();
        o["qty_fisik"] = r["qty_fisik"].as<int>();
        o["selisih_qty"] = r["selisih_qty"].as<int>();
        o["selisih_nilai"] = static_cast<Json::Int64>(r["selisih_nilai"].as<int64_t>());
        o["status_opname"] = r["status_opname"].as<std::string>();
        o["approved_by"] = r["approved_by"].isNull() ? "" : r["approved_by"].as<std::string>();
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PersediaanController::createOpname(const drogon::HttpRequestPtr& req,
                                        std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::STOCK_UPDATE_OPNAME, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("sku_id") || !json->isMember("qty_fisik")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "sku_id dan qty_fisik wajib diisi."));
        return;
    }
    int64_t skuId = (*json)["sku_id"].asInt64();
    int qtyFisik = (*json)["qty_fisik"].asInt();
    std::string tanggal = json->get("tanggal", "2026-11-30").asString();
    std::string ket = json->get("keterangan", "Berita Acara Stock Opname").asString();

    auto itemRes = db->execSqlSync(
        "SELECT stok_total, nilai_total, hpp_standar, kode_akun_persediaan FROM tb_item WHERE sku_id = ?", skuId
    );
    if (itemRes.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "SKU tidak ditemukan.")); return; }

    int qtySistem = itemRes[0]["stok_total"].as<int>();
    int64_t nilaiSistem = itemRes[0]["nilai_total"].as<int64_t>();
    int64_t unitCost = (qtySistem > 0) ? (nilaiSistem / qtySistem) : itemRes[0]["hpp_standar"].as<int64_t>();
    int selisihQty = qtyFisik - qtySistem;
    int64_t selisihNilai = std::abs(static_cast<int64_t>(selisihQty) * unitCost);
    std::string akunPers = itemRes[0]["kode_akun_persediaan"].as<std::string>();

    // Prefix WAJIB OPN-, bukan SO- (Bab 7.3)
    std::string noOpn = DbJournalService::nextDocNumber(db, "tb_stock_opname", "no_opname", "OPN-");
    auto r = db->execSqlSync(
        "INSERT INTO tb_stock_opname (no_opname, tanggal, sku_id, kode_akun_persediaan, qty_sistem, qty_fisik, selisih_qty, selisih_nilai, status_opname, keterangan, created_by) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 'DRAFT', ?, ?)",
        noOpn, tanggal, skuId, akunPers, qtySistem, qtyFisik, selisihQty, selisihNilai, ket, user.username
    );

    Json::Value body;
    body["ok"] = true;
    body["opname_id"] = static_cast<Json::Int64>(r.insertId());
    body["no_opname"] = noOpn;
    body["selisih_qty"] = selisihQty;
    body["selisih_nilai"] = static_cast<Json::Int64>(selisihNilai);
    body["status_opname"] = "DRAFT";
    cb(DbJournalService::jsonResponse(body, drogon::k201Created));
}

void PersediaanController::approveOpname(const drogon::HttpRequestPtr& req,
                                         std::function<void(const drogon::HttpResponsePtr&)>&& cb,
                                         int64_t opnameId) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::STOCK_APPROVE_OPNAME, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto op = db->execSqlSync(
        "SELECT opname_id, no_opname, CAST(tanggal AS CHAR) AS tgl, sku_id, kode_akun_persediaan, qty_fisik, selisih_qty, selisih_nilai, status_opname "
        "FROM tb_stock_opname WHERE opname_id = ?", opnameId
    );
    if (op.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Stock opname tidak ditemukan.")); return; }
    if (op[0]["status_opname"].as<std::string>() == "APPROVED") {
        cb(DbJournalService::errorResponse(drogon::k409Conflict, "Stock opname sudah disetujui."));
        return;
    }

    auto trans = db->newTransaction();
    try {
        std::string noOpn = op[0]["no_opname"].as<std::string>();
        std::string tgl = op[0]["tgl"].as<std::string>();
        int selQty = op[0]["selisih_qty"].as<int>();
        int64_t selNilai = op[0]["selisih_nilai"].as<int64_t>();
        std::string akunPers = op[0]["kode_akun_persediaan"].as<std::string>();

        trans->execSqlSync("UPDATE tb_stock_opname SET status_opname = 'APPROVED', approved_by = ? WHERE opname_id = ?", user.username, opnameId);

        int64_t jid = 0;
        if (selNilai > 0 && selQty != 0) {
            std::vector<JurnalLine> lines;
            if (selQty < 0) {
                lines.push_back({"5.1.3.01", "Selisih Penyesuaian Persediaan", selNilai, 0, "Selisih kurang " + noOpn});
                lines.push_back({akunPers, "Persediaan", 0, selNilai, "Koreksi persediaan " + noOpn});
            } else {
                lines.push_back({akunPers, "Persediaan", selNilai, 0, "Selisih lebih " + noOpn});
                lines.push_back({"5.1.3.01", "Selisih Penyesuaian Persediaan", 0, selNilai, "Koreksi opname " + noOpn});
            }
            jid = DbJournalService::postJournalInTx(
                trans, periode.periode_id, tgl, noOpn, "EVT_STOCK_OPNAME", "STOCK_OPNAME", opnameId,
                "Approval Berita Acara Stock Opname " + noOpn, lines, user.username
            );
            if (!op[0]["sku_id"].isNull()) {
                int64_t skuId = op[0]["sku_id"].as<int64_t>();
                int qtyFisik = op[0]["qty_fisik"].as<int>();
                int64_t deltaVal = (selQty < 0) ? -selNilai : selNilai;
                trans->execSqlSync("UPDATE tb_item SET stok_total = ?, nilai_total = GREATEST(0, nilai_total + ?) WHERE sku_id = ?", qtyFisik, deltaVal, skuId);
                DbJournalService::checkAndCreateRopSpp(trans, skuId, user.username);
            }
        }

        Json::Value body;
        body["ok"] = true;
        body["no_opname"] = noOpn;
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

} // namespace semesta::controllers

