#pragma once

#include <drogon/HttpController.h>

namespace semesta::controllers {

class PembelianController : public drogon::HttpController<PembelianController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PembelianController::listPembelian, "/api/pembelian", drogon::Get);
    ADD_METHOD_TO(PembelianController::createPo, "/api/pembelian/po", drogon::Post);
    ADD_METHOD_TO(PembelianController::approveLpb, "/api/pembelian/{1}/lpb", drogon::Post);
    ADD_METHOD_TO(PembelianController::returBeli, "/api/pembelian/{1}/retur", drogon::Post);
    ADD_METHOD_TO(PembelianController::bayarUtang, "/api/pembelian/{1}/bayar", drogon::Post);
    ADD_METHOD_TO(PembelianController::beliTunai, "/api/pembelian/tunai", drogon::Post);
    ADD_METHOD_TO(PembelianController::beliAset, "/api/pembelian/aset", drogon::Post);
    ADD_METHOD_TO(PembelianController::listKasKecil, "/api/pembelian/kas-kecil", drogon::Get);
    ADD_METHOD_TO(PembelianController::postKasKecil, "/api/pembelian/kas-kecil", drogon::Post);
    ADD_METHOD_TO(PembelianController::kartuUtang, "/api/pembelian/kartu-utang", drogon::Get);
    ADD_METHOD_TO(PembelianController::listSpp, "/api/pembelian/spp", drogon::Get);
    METHOD_LIST_END

    void listPembelian(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void createPo(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void approveLpb(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void returBeli(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void bayarUtang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t trxId);
    void beliTunai(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void beliAset(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listKasKecil(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void postKasKecil(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void kartuUtang(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listSpp(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
};

} // namespace semesta::controllers

