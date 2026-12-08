#pragma once

#include <drogon/HttpController.h>

namespace semesta::controllers {

class PersediaanController : public drogon::HttpController<PersediaanController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(PersediaanController::kartuStok, "/api/persediaan/kartu-stok", drogon::Get);
    ADD_METHOD_TO(PersediaanController::listSpk, "/api/persediaan/spk", drogon::Get);
    ADD_METHOD_TO(PersediaanController::createSpk, "/api/persediaan/spk", drogon::Post);
    ADD_METHOD_TO(PersediaanController::selesaiSpk, "/api/persediaan/spk/{1}/selesai", drogon::Post);
    ADD_METHOD_TO(PersediaanController::createSpb, "/api/persediaan/spb", drogon::Post);
    ADD_METHOD_TO(PersediaanController::listOpname, "/api/persediaan/opname", drogon::Get);
    ADD_METHOD_TO(PersediaanController::createOpname, "/api/persediaan/opname", drogon::Post);
    ADD_METHOD_TO(PersediaanController::approveOpname, "/api/persediaan/opname/{1}/approve", drogon::Post);
    METHOD_LIST_END

    void kartuStok(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listSpk(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void createSpk(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void selesaiSpk(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t prodId);
    void createSpb(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listOpname(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void createOpname(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void approveOpname(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb, int64_t opnameId);
};

} // namespace semesta::controllers

