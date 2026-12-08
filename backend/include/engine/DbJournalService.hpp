#pragma once

#include "engine/AccountingEngine.hpp"
#include "engine/Types.hpp"
#include <drogon/drogon.h>
#include <json/json.h>
#include <memory>
#include <string>
#include <vector>

namespace semesta::service {

struct AuthUser {
    int64_t user_id = 0;
    std::string username;
    std::string full_name;
    std::string role_code;
    engine::Role role = engine::Role::UNKNOWN;
};

struct ActivePeriode {
    int64_t periode_id = 1;
    std::string bulan_tahun;
    std::string tgl_mulai;
    std::string tgl_selesai;
    engine::PeriodeStatus status = engine::PeriodeStatus::OPEN;
    std::string status_str = "OPEN";
};

class DbJournalService {
public:
    static drogon::HttpResponsePtr jsonResponse(const Json::Value& body,
                                               drogon::HttpStatusCode code = drogon::k200OK);
    static drogon::HttpResponsePtr errorResponse(drogon::HttpStatusCode code,
                                                const std::string& message);

    static bool authenticate(const drogon::HttpRequestPtr& req,
                             const drogon::orm::DbClientPtr& db,
                             AuthUser& outUser,
                             drogon::HttpResponsePtr& outErrResp);

    static bool requirePermission(const drogon::HttpRequestPtr& req,
                                  const drogon::orm::DbClientPtr& db,
                                  engine::Permission perm,
                                  AuthUser& outUser,
                                  drogon::HttpResponsePtr& outErrResp);

    static ActivePeriode getActivePeriode(const drogon::orm::DbClientPtr& db);

    // Posting jurnal ke dalam transaksi DB aktif; melempar std::runtime_error jika tidak seimbang
    static int64_t postJournalInTx(const std::shared_ptr<drogon::orm::Transaction>& trans,
                                   int64_t periodeId,
                                   const std::string& tanggal,
                                   const std::string& noBukti,
                                   const std::string& kodeEvent,
                                   const std::string& sumber,
                                   int64_t refId,
                                   const std::string& keterangan,
                                   const std::vector<engine::JurnalLine>& lines,
                                   const std::string& createdBy);

    // Log error transaksi ke tb_log_error (di luar transaksi yang di-rollback)
    static void logError(const drogon::orm::DbClientPtr& db,
                         const std::string& modul,
                         const std::string& pesan,
                         const std::string& detailJson = "{}",
                         int64_t userId = 0);

    // Cek & buat draft SPP otomatis apabila stok <= ROP
    static void checkAndCreateRopSpp(const std::shared_ptr<drogon::orm::Transaction>& trans,
                                     int64_t skuId,
                                     const std::string& createdBy);

    // Generator nomor bukti berurutan (e.g. PO-021, FJ-021, OPN-002)
    static std::string nextDocNumber(const drogon::orm::DbClientPtr& db,
                                     const std::string& table,
                                     const std::string& column,
                                     const std::string& prefix);

    static std::string nextJournalProof(const std::shared_ptr<drogon::orm::Transaction>& trans,
                                        const std::string& prefix);
};

} // namespace semesta::service

