#include "engine/DbJournalService.hpp"

#include <cstdio>
#include <stdexcept>

namespace semesta::service {

drogon::HttpResponsePtr DbJournalService::jsonResponse(const Json::Value& body,
                                                       drogon::HttpStatusCode code) {
    auto resp = drogon::HttpResponse::newHttpJsonResponse(body);
    resp->setStatusCode(code);
    resp->addHeader("Cache-Control", "no-store");
    return resp;
}

drogon::HttpResponsePtr DbJournalService::errorResponse(drogon::HttpStatusCode code,
                                                        const std::string& message) {
    Json::Value err;
    err["ok"] = false;
    err["error"] = message;
    return jsonResponse(err, code);
}

bool DbJournalService::authenticate(const drogon::HttpRequestPtr& req,
                                    const drogon::orm::DbClientPtr& db,
                                    AuthUser& outUser,
                                    drogon::HttpResponsePtr& outErrResp) {
    std::string token;
    auto authHeader = req->getHeader("authorization");
    if (authHeader.rfind("Bearer ", 0) == 0) {
        token = authHeader.substr(7);
    }
    if (token.empty()) {
        token = req->getCookie("sb_session");
    }
    if (token.empty()) {
        outErrResp = errorResponse(drogon::k401Unauthorized, "Sesi tidak ditemukan. Silakan login terlebih dahulu.");
        return false;
    }

    auto res = db->execSqlSync(
        "SELECT u.user_id, u.username, u.full_name, u.role_code "
        "FROM tb_sessions s "
        "JOIN tb_users_role u ON s.user_id = u.user_id "
        "WHERE s.token = ? AND s.expires_at > NOW() AND u.is_active = 1 LIMIT 1",
        token
    );
    if (res.empty()) {
        outErrResp = errorResponse(drogon::k401Unauthorized, "Sesi kadaluarsa atau tidak valid.");
        return false;
    }

    outUser.user_id = res[0]["user_id"].as<int64_t>();
    outUser.username = res[0]["username"].as<std::string>();
    outUser.full_name = res[0]["full_name"].as<std::string>();
    outUser.role_code = res[0]["role_code"].as<std::string>();
    outUser.role = engine::AccountingEngine::parseRole(outUser.role_code);
    return true;
}

bool DbJournalService::requirePermission(const drogon::HttpRequestPtr& req,
                                         const drogon::orm::DbClientPtr& db,
                                         engine::Permission perm,
                                         AuthUser& outUser,
                                         drogon::HttpResponsePtr& outErrResp) {
    if (!authenticate(req, db, outUser, outErrResp)) {
        return false;
    }
    if (!engine::AccountingEngine::hasPermission(outUser.role, perm)) {
        outErrResp = errorResponse(
            drogon::k403Forbidden,
            "Akses ditolak untuk role " + outUser.role_code + " pada aksi ini."
        );
        return false;
    }
    return true;
}

ActivePeriode DbJournalService::getActivePeriode(const drogon::orm::DbClientPtr& db) {
    auto res = db->execSqlSync(
        "SELECT periode_id, bulan_tahun, CAST(tgl_mulai AS CHAR) AS tgl_mulai, "
        "CAST(tgl_selesai AS CHAR) AS tgl_selesai, status_periode "
        "FROM tb_periode ORDER BY periode_id DESC LIMIT 1"
    );
    ActivePeriode p;
    if (!res.empty()) {
        p.periode_id = res[0]["periode_id"].as<int64_t>();
        p.bulan_tahun = res[0]["bulan_tahun"].as<std::string>();
        p.tgl_mulai = res[0]["tgl_mulai"].as<std::string>();
        p.tgl_selesai = res[0]["tgl_selesai"].as<std::string>();
        p.status_str = res[0]["status_periode"].as<std::string>();
        p.status = engine::AccountingEngine::parsePeriodeStatus(p.status_str);
    }
    return p;
}

int64_t DbJournalService::postJournalInTx(const std::shared_ptr<drogon::orm::Transaction>& trans,
                                          int64_t periodeId,
                                          const std::string& tanggal,
                                          const std::string& noBukti,
                                          const std::string& kodeEvent,
                                          const std::string& sumber,
                                          int64_t refId,
                                          const std::string& keterangan,
                                          const std::vector<engine::JurnalLine>& lines,
                                          const std::string& createdBy) {
    int64_t totalDr = 0, totalCr = 0;
    std::string err;
    if (!engine::AccountingEngine::validateJurnalBalance(lines, totalDr, totalCr, err)) {
        throw std::runtime_error(err);
    }

    auto hdrRes = trans->execSqlSync(
        "INSERT INTO tb_jurnal_umum "
        "(periode_id, tanggal, no_bukti, kode_event, sumber, ref_id, keterangan, total_debit, total_kredit, created_by) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
        periodeId, tanggal, noBukti, kodeEvent, sumber, refId, keterangan, totalDr, totalCr, createdBy
    );
    int64_t jurnalId = static_cast<int64_t>(hdrRes.insertId());

    for (const auto& line : lines) {
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_detail (jurnal_id, kode_akun, debit, kredit, uraian, created_by) "
            "VALUES (?, ?, ?, ?, ?, ?)",
            jurnalId, line.kode_akun, line.debit, line.kredit, line.uraian, createdBy
        );
    }
    return jurnalId;
}

void DbJournalService::logError(const drogon::orm::DbClientPtr& db,
                                const std::string& modul,
                                const std::string& pesan,
                                const std::string& detailJson,
                                int64_t userId) {
    try {
        if (userId > 0) {
            db->execSqlSync(
                "INSERT INTO tb_log_error (modul, pesan_error, detail_json, user_id) VALUES (?, ?, ?, ?)",
                modul, pesan, detailJson, userId
            );
        } else {
            db->execSqlSync(
                "INSERT INTO tb_log_error (modul, pesan_error, detail_json) VALUES (?, ?, ?)",
                modul, pesan, detailJson
            );
        }
    } catch (...) {
        // Jangan biarkan kegagalan logging menimpa respon error utama
    }
}

void DbJournalService::checkAndCreateRopSpp(const std::shared_ptr<drogon::orm::Transaction>& trans,
                                            int64_t skuId,
                                            const std::string& createdBy) {
    auto res = trans->execSqlSync(
        "SELECT kode_sku, stok_total, rop FROM tb_item WHERE sku_id = ?",
        skuId
    );
    if (res.empty()) return;
    int stok = res[0]["stok_total"].as<int>();
    int rop = res[0]["rop"].as<int>();
    if (stok <= rop) {
        auto existing = trans->execSqlSync(
            "SELECT spp_id FROM tb_spp_draft WHERE sku_id = ? AND status_spp = 'DRAFT' LIMIT 1",
            skuId
        );
        if (existing.empty()) {
            auto cntRes = trans->execSqlSync("SELECT COALESCE(MAX(spp_id), 0) + 1 AS nxt FROM tb_spp_draft");
            int64_t nxt = cntRes[0]["nxt"].as<int64_t>();
            char buf[32];
            std::snprintf(buf, sizeof(buf), "SPP-%03lld", static_cast<long long>(nxt));
            int qtyRek = std::max(rop * 2 - stok, 20);
            trans->execSqlSync(
                "INSERT INTO tb_spp_draft (no_spp, sku_id, stok_saat_ini, rop, qty_rekomendasi, status_spp, created_by) "
                "VALUES (?, ?, ?, ?, ?, 'DRAFT', ?)",
                std::string(buf), skuId, stok, rop, qtyRek, createdBy
            );
        }
    }
}

std::string DbJournalService::nextDocNumber(const drogon::orm::DbClientPtr& db,
                                            const std::string& table,
                                            const std::string& column,
                                            const std::string& prefix) {
    auto res = db->execSqlSync(
        "SELECT COUNT(*) + 1 AS nxt FROM `" + table + "` WHERE `" + column + "` LIKE ?",
        prefix + "%"
    );
    int64_t nxt = res.empty() ? 1 : res[0]["nxt"].as<int64_t>();
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%s%03lld", prefix.c_str(), static_cast<long long>(nxt));
    return std::string(buf);
}

std::string DbJournalService::nextJournalProof(const std::shared_ptr<drogon::orm::Transaction>& trans,
                                               const std::string& prefix) {
    auto res = trans->execSqlSync(
        "SELECT COUNT(*) + 1 AS nxt FROM tb_jurnal_umum WHERE no_bukti LIKE ?",
        prefix + "%"
    );
    int64_t nxt = res.empty() ? 1 : res[0]["nxt"].as<int64_t>();
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%s%03lld", prefix.c_str(), static_cast<long long>(nxt));
    return std::string(buf);
}

} // namespace semesta::service

