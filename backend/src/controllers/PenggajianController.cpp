#include "controllers/PenggajianController.hpp"
#include "engine/AccountingEngine.hpp"
#include "engine/DbJournalService.hpp"

#include <cmath>
#include <stdexcept>
#include <vector>

namespace semesta::controllers {

using service::DbJournalService;
using engine::JurnalLine;
using engine::Permission;
using engine::PeriodeStatus;

void PenggajianController::listPayroll(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::HR && user.role != engine::Role::ACC && user.role != engine::Role::CASHIER) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Hanya HRD, Akuntansi, atau Kasir yang dapat mengakses modul Penggajian."));
        return;
    }

    auto absRes = db->execSqlSync(
        "SELECT a.absensi_id, a.karyawan_id, k.nik, k.nama, k.jabatan, k.tipe, CAST(a.tanggal AS CHAR) AS tgl, "
        "CAST(a.jam_kerja AS DOUBLE) AS jam_kerja, a.hari_hadir, a.upah_dihitung, a.keterangan "
        "FROM tb_absensi_jam_kerja a JOIN tb_karyawan k ON a.karyawan_id = k.karyawan_id ORDER BY a.absensi_id DESC"
    );
    Json::Value absArr(Json::arrayValue);
    for (const auto& r : absRes) {
        Json::Value o;
        o["absensi_id"] = static_cast<Json::Int64>(r["absensi_id"].as<int64_t>());
        o["nik"] = r["nik"].as<std::string>();
        o["nama"] = r["nama"].as<std::string>();
        o["jabatan"] = r["jabatan"].as<std::string>();
        o["tipe"] = r["tipe"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["jam_kerja"] = r["jam_kerja"].as<double>();
        o["hari_hadir"] = r["hari_hadir"].as<int>();
        o["upah_dihitung"] = static_cast<Json::Int64>(r["upah_dihitung"].as<int64_t>());
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        absArr.append(o);
    }

    auto gajiRes = db->execSqlSync(
        "SELECT gaji_id, no_bukti, CAST(tanggal AS CHAR) AS tgl, jenis_proses, total_upah_perajin, total_gaji_staf, total_beban, keterangan, created_by "
        "FROM tb_penggajian ORDER BY tanggal DESC, gaji_id DESC"
    );
    Json::Value gajiArr(Json::arrayValue);
    for (const auto& r : gajiRes) {
        Json::Value o;
        o["gaji_id"] = static_cast<Json::Int64>(r["gaji_id"].as<int64_t>());
        o["no_bukti"] = r["no_bukti"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["jenis_proses"] = r["jenis_proses"].as<std::string>();
        o["total_upah_perajin"] = static_cast<Json::Int64>(r["total_upah_perajin"].as<int64_t>());
        o["total_gaji_staf"] = static_cast<Json::Int64>(r["total_gaji_staf"].as<int64_t>());
        o["total_beban"] = static_cast<Json::Int64>(r["total_beban"].as<int64_t>());
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        o["created_by"] = r["created_by"].as<std::string>();
        gajiArr.append(o);
    }

    auto utangRes = db->execSqlSync(
        "SELECT ug.utang_gaji_id, ug.gaji_id, g.no_bukti, CAST(ug.tanggal AS CHAR) AS tgl, ug.nominal_awal, ug.sisa_utang, ug.status_lunas "
        "FROM tb_utang_gaji ug JOIN tb_penggajian g ON ug.gaji_id = g.gaji_id ORDER BY ug.utang_gaji_id DESC"
    );
    Json::Value utangArr(Json::arrayValue);
    for (const auto& r : utangRes) {
        Json::Value o;
        o["utang_gaji_id"] = static_cast<Json::Int64>(r["utang_gaji_id"].as<int64_t>());
        o["gaji_id"] = static_cast<Json::Int64>(r["gaji_id"].as<int64_t>());
        o["no_bukti"] = r["no_bukti"].as<std::string>();
        o["tanggal"] = r["tgl"].as<std::string>();
        o["nominal_awal"] = static_cast<Json::Int64>(r["nominal_awal"].as<int64_t>());
        o["sisa_utang"] = static_cast<Json::Int64>(r["sisa_utang"].as<int64_t>());
        o["status_lunas"] = r["status_lunas"].as<std::string>();
        utangArr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["absensi"] = absArr;
    body["penggajian"] = gajiArr;
    body["utang_gaji"] = utangArr;
    cb(DbJournalService::jsonResponse(body));
}

void PenggajianController::inputAbsensi(const drogon::HttpRequestPtr& req,
                                        std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::PAYROLL_INPUT_JAM, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("karyawan_id")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "karyawan_id wajib diisi."));
        return;
    }
    int64_t karId = (*json)["karyawan_id"].asInt64();
    std::string tanggal = json->get("tanggal", "2026-11-28").asString();
    double jamKerja = json->get("jam_kerja", 0.0).asDouble();
    int hariHadir = json->get("hari_hadir", 0).asInt();
    std::string ket = json->get("keterangan", "Kartu jam kerja & presensi").asString();

    auto kar = db->execSqlSync("SELECT tipe, tarif_jam, gaji_tetap FROM tb_karyawan WHERE karyawan_id = ?", karId);
    if (kar.empty()) { cb(DbJournalService::errorResponse(drogon::k404NotFound, "Karyawan tidak ditemukan.")); return; }

    std::string tipe = kar[0]["tipe"].as<std::string>();
    int64_t upah = (tipe == "PERAJIN")
        ? static_cast<int64_t>(std::llround(jamKerja * static_cast<double>(kar[0]["tarif_jam"].as<int64_t>())))
        : static_cast<int64_t>(std::llround((static_cast<double>(hariHadir) / 25.0) * static_cast<double>(kar[0]["gaji_tetap"].as<int64_t>())));

    auto r = db->execSqlSync(
        "INSERT INTO tb_absensi_jam_kerja (karyawan_id, periode_id, tanggal, jam_kerja, hari_hadir, upah_dihitung, keterangan, created_by) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?)",
        karId, periode.periode_id, tanggal, jamKerja, hariHadir, upah, ket, user.username
    );

    Json::Value body;
    body["ok"] = true;
    body["absensi_id"] = static_cast<Json::Int64>(r.insertId());
    body["upah_dihitung"] = static_cast<Json::Int64>(upah);
    cb(DbJournalService::jsonResponse(body, drogon::k201Created));
}

void PenggajianController::prosesPayroll(const drogon::HttpRequestPtr& req,
                                         std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }
    if (user.role != engine::Role::HR && user.role != engine::Role::ACC && user.role != engine::Role::CASHIER) {
        cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Role tidak berwenang memproses penggajian."));
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("jenis_proses")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "jenis_proses wajib diisi (TUNAI / AKRUAL / PELUNASAN)."));
        return;
    }
    std::string jenis = (*json)["jenis_proses"].asString();
    std::string tanggal = json->get("tanggal", "2026-11-28").asString();
    int64_t upahPerajin = json->get("total_upah_perajin", 0).asInt64();
    int64_t gajiStaf = json->get("total_gaji_staf", 0).asInt64();
    int64_t totalBeban = upahPerajin + gajiStaf;
    std::string ket = json->get("keterangan", "Proses Penggajian " + jenis).asString();

    auto trans = db->newTransaction();
    try {
        std::string prefix = (jenis == "AKRUAL") ? "BM-" : "BKK-";
        std::string noBukti = DbJournalService::nextJournalProof(trans, prefix);
        std::vector<JurnalLine> lines;
        std::string evt;

        if (jenis == "TUNAI") {
            if (totalBeban <= 0) throw std::runtime_error("Total upah dan gaji harus > 0.");
            evt = "EVT_PAYROLL_TUNAI";
            lines = {
                {"6.1.1.01", "Beban Gaji dan Upah", totalBeban, 0, "Upah perajin + gaji staf (akun tunggal)"},
                {"1.1.1.01", "Kas dan Bank", 0, totalBeban, "Pembayaran tunai gaji"}
            };
        } else if (jenis == "AKRUAL") {
            if (totalBeban <= 0) throw std::runtime_error("Total akrual gaji harus > 0.");
            evt = "EVT_PAYROLL_AKRUAL";
            lines = {
                {"6.1.1.01", "Beban Gaji dan Upah", totalBeban, 0, "Akrual beban gaji & upah"},
                {"2.1.2.01", "Utang Gaji dan Upah", 0, totalBeban, "Utang gaji akhir periode"}
            };
        } else if (jenis == "PELUNASAN") {
            int64_t utangId = json->get("utang_gaji_id", 0).asInt64();
            int64_t nominalBayar = totalBeban;
            if (utangId > 0) {
                auto uRes = trans->execSqlSync("SELECT sisa_utang FROM tb_utang_gaji WHERE utang_gaji_id = ? FOR UPDATE", utangId);
                if (uRes.empty()) throw std::runtime_error("Data utang gaji tidak ditemukan.");
                int64_t sisa = uRes[0]["sisa_utang"].as<int64_t>();
                if (sisa <= 0) throw std::runtime_error("Utang gaji sudah lunas.");
                if (nominalBayar <= 0) nominalBayar = sisa;
                if (nominalBayar > sisa) throw std::runtime_error("Nominal melebihi sisa utang gaji.");
                int64_t sisaBaru = sisa - nominalBayar;
                trans->execSqlSync(
                    "UPDATE tb_utang_gaji SET sisa_utang = ?, status_lunas = ? WHERE utang_gaji_id = ?",
                    sisaBaru, (sisaBaru == 0 ? "LUNAS" : "TERBUKA"), utangId
                );
            }
            if (nominalBayar <= 0) throw std::runtime_error("Nominal pelunasan utang gaji harus > 0.");
            totalBeban = nominalBayar;
            evt = "EVT_PAYROLL_LUNAS";
            lines = {
                {"2.1.2.01", "Utang Gaji dan Upah", nominalBayar, 0, "Pelunasan utang gaji & upah"},
                {"1.1.1.01", "Kas dan Bank", 0, nominalBayar, "Pembayaran kas pelunasan gaji"}
            };
        } else {
            throw std::runtime_error("jenis_proses tidak valid.");
        }

        auto gRes = trans->execSqlSync(
            "INSERT INTO tb_penggajian (no_bukti, periode_id, tanggal, jenis_proses, total_upah_perajin, total_gaji_staf, total_beban, keterangan, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)",
            noBukti, periode.periode_id, tanggal, jenis, upahPerajin, gajiStaf, totalBeban, ket, user.username
        );
        int64_t gajiId = static_cast<int64_t>(gRes.insertId());
        if (jenis == "AKRUAL") {
            trans->execSqlSync(
                "INSERT INTO tb_utang_gaji (gaji_id, tanggal, nominal_awal, sisa_utang, status_lunas, created_by) "
                "VALUES (?, ?, ?, ?, 'TERBUKA', ?)",
                gajiId, tanggal, totalBeban, totalBeban, user.username
            );
        }

        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noBukti, evt, "PENGGAJIAN", gajiId,
            ket + " (" + noBukti + ")", lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["gaji_id"] = static_cast<Json::Int64>(gajiId);
        body["no_bukti"] = noBukti;
        body["total_beban"] = static_cast<Json::Int64>(totalBeban);
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

} // namespace semesta::controllers

