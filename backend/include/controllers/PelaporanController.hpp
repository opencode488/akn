#pragma once

#include <drogon/HttpController.h>

namespace semesta::controllers {

class PelaporanController : public drogon::HttpController<PelaporanController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PelaporanController::listJurnal, "/api/pelaporan/jurnal", drogon::Get);
    ADD_METHOD_TO(PelaporanController::bukuBesar, "/api/pelaporan/buku-besar", drogon::Get);
    ADD_METHOD_TO(PelaporanController::neracaSaldo, "/api/pelaporan/neraca-saldo", drogon::Get);
    ADD_METHOD_TO(PelaporanController::laporanKeuangan, "/api/pelaporan/laporan-keuangan", drogon::Get);
    ADD_METHOD_TO(PelaporanController::postPendanaan, "/api/pelaporan/pendanaan", drogon::Post);
    ADD_METHOD_TO(PelaporanController::getParameter, "/api/pelaporan/parameter", drogon::Get);
    ADD_METHOD_TO(PelaporanController::updateParameter, "/api/pelaporan/parameter", drogon::Put);
    ADD_METHOD_TO(PelaporanController::generateAjp, "/api/pelaporan/ajp", drogon::Post);
    ADD_METHOD_TO(PelaporanController::closingPeriode, "/api/pelaporan/closing", drogon::Post);
    ADD_METHOD_TO(PelaporanController::importKronologi, "/api/pelaporan/import-kronologi", drogon::Post);
    ADD_METHOD_TO(PelaporanController::listLogError, "/api/pelaporan/log-error", drogon::Get);
    METHOD_LIST_END

    void listJurnal(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void bukuBesar(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void neracaSaldo(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void laporanKeuangan(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void postPendanaan(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void getParameter(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void updateParameter(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void generateAjp(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void closingPeriode(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void importKronologi(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listLogError(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
};

} // namespace semesta::controllers

