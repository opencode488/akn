#pragma once

#include <drogon/HttpController.h>

namespace semesta::controllers {

class PenjualanController : public drogon::HttpController<PenjualanController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PenjualanController::listPenjualan, "/api/penjualan", drogon::Get);
    ADD_METHOD_TO(PenjualanController::createSo, "/api/penjualan/so", drogon::Post);
    ADD_METHOD_TO(PenjualanController::kirimSo, "/api/penjualan/{1}/kirim", drogon::Post);
    ADD_METHOD_TO(PenjualanController::cashSales, "/api/penjualan/tunai", drogon::Post);
    ADD_METHOD_TO(PenjualanController::returJual, "/api/penjualan/{1}/retur", drogon::Post);
    ADD_METHOD_TO(PenjualanController::bayarPiutang, "/api/penjualan/{1}/bayar", drogon::Post);
    ADD_METHOD_TO(PenjualanController::hapusPiutang, "/api/penjualan/{1}/hapus", drogon::Post);
    ADD_METHOD_TO(PenjualanController::pulihPiutang, "/api/penjualan/{1}/pulih", drogon::Post);
    ADD_METHOD_TO(PenjualanController::agingPiutang, "/api/penjualan/aging", drogon::Get);
    ADD_METHOD_TO(PenjualanController::kartuPiutang, "/api/penjualan/kartu-piutang", drogon::Get);
    ADD_METHOD_TO(PenjualanController::oportunitasDiskon, "/api/penjualan/oportunitas-diskon", drogon::Get);
    METHOD_LIST_END

    void listPenjualan(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void createSo(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void kirimSo(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void cashSales(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void returJual(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void bayarPiutang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void hapusPiutang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void pulihPiutang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void agingPiutang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void kartuPiutang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void oportunitasDiskon(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
};

} // namespace semesta::controllers

