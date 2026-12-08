#include "controllers/AuthController.hpp"
#include "engine/DbJournalService.hpp"
#include "engine/PasswordHasher.hpp"

namespace semesta::controllers {

using service::DbJournalService;
using engine::PasswordHasher;

void AuthController::login(const drogon::HttpRequestPtr& req,
                           std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    auto json = req->getJsonObject();
    if (!json || !json->isMember("username") || !json->isMember("password")) {
        callback(DbJournalService::errorResponse(drogon::k400BadRequest, "Username dan password wajib diisi."));
        return;
    }
    std::string username = (*json)["username"].asString();
    std::string password = (*json)["password"].asString();

    auto db = drogon::app().getDbClient();
    auto res = db->execSqlSync(
        "SELECT user_id, username, password_hash, full_name, role_code, is_active "
        "FROM tb_users_role WHERE username = ? LIMIT 1",
        username
    );
    if (res.empty() || res[0]["is_active"].as<int>() == 0) {
        callback(DbJournalService::errorResponse(drogon::k401Unauthorized, "Username tidak ditemukan atau nonaktif."));
        return;
    }

    std::string storedHash = res[0]["password_hash"].as<std::string>();
    if (!PasswordHasher::verifyPassword(password, storedHash)) {
        callback(DbJournalService::errorResponse(drogon::k401Unauthorized, "Password salah."));
        return;
    }

    int64_t userId = res[0]["user_id"].as<int64_t>();
    std::string token = PasswordHasher::generateSessionToken();
    db->execSqlSync(
        "INSERT INTO tb_sessions (token, user_id, expires_at) VALUES (?, ?, DATE_ADD(NOW(), INTERVAL 24 HOUR))",
        token, userId
    );

    auto periode = DbJournalService::getActivePeriode(db);

    Json::Value body;
    body["ok"] = true;
    body["token"] = token;
    body["user"]["user_id"] = static_cast<Json::Int64>(userId);
    body["user"]["username"] = res[0]["username"].as<std::string>();
    body["user"]["full_name"] = res[0]["full_name"].as<std::string>();
    body["user"]["role_code"] = res[0]["role_code"].as<std::string>();
    body["periode"]["periode_id"] = static_cast<Json::Int64>(periode.periode_id);
    body["periode"]["bulan_tahun"] = periode.bulan_tahun;
    body["periode"]["status_periode"] = periode.status_str;

    auto resp = DbJournalService::jsonResponse(body, drogon::k200OK);
    drogon::Cookie cookie("sb_session", token);
    cookie.setHttpOnly(true);
    cookie.setPath("/");
    cookie.setMaxAge(86400);
    resp->addCookie(cookie);
    callback(resp);
}

void AuthController::logout(const drogon::HttpRequestPtr& req,
                            std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    auto db = drogon::app().getDbClient();
    std::string token;
    auto authHeader = req->getHeader("authorization");
    if (authHeader.rfind("Bearer ", 0) == 0) token = authHeader.substr(7);
    if (token.empty()) token = req->getCookie("sb_session");
    if (!token.empty()) {
        db->execSqlSync("DELETE FROM tb_sessions WHERE token = ?", token);
    }

    Json::Value body;
    body["ok"] = true;
    body["message"] = "Logout berhasil.";
    auto resp = DbJournalService::jsonResponse(body, drogon::k200OK);
    drogon::Cookie cookie("sb_session", "");
    cookie.setPath("/");
    cookie.setMaxAge(0);
    resp->addCookie(cookie);
    callback(resp);
}

void AuthController::me(const drogon::HttpRequestPtr& req,
                        std::function<void(const drogon::HttpResponsePtr&)>&& callback) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) {
        callback(errResp);
        return;
    }
    auto periode = DbJournalService::getActivePeriode(db);

    Json::Value body;
    body["ok"] = true;
    body["user"]["user_id"] = static_cast<Json::Int64>(user.user_id);
    body["user"]["username"] = user.username;
    body["user"]["full_name"] = user.full_name;
    body["user"]["role_code"] = user.role_code;
    body["periode"]["periode_id"] = static_cast<Json::Int64>(periode.periode_id);
    body["periode"]["bulan_tahun"] = periode.bulan_tahun;
    body["periode"]["tgl_mulai"] = periode.tgl_mulai;
    body["periode"]["tgl_selesai"] = periode.tgl_selesai;
    body["periode"]["status_periode"] = periode.status_str;
    callback(DbJournalService::jsonResponse(body));
}

} // namespace semesta::controllers

