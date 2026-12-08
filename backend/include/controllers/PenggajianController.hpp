#pragma once

#include <drogon/HttpController.h>

namespace semesta::controllers {

class PenggajianController : public drogon::HttpController<PenggajianController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PenggajianController::listPayroll, "/api/penggajian", drogon::Get);
    ADD_METHOD_TO(PenggajianController::inputAbsensi, "/api/penggajian/absensi", drogon::Post);
    ADD_METHOD_TO(PenggajianController::prosesPayroll, "/api/penggajian/hitung", drogon::Post);
    METHOD_LIST_END

    void listPayroll(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void inputAbsensi(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void prosesPayroll(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
};

} // namespace semesta::controllers

