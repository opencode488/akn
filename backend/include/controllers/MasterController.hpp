#pragma once

#include <drogon/HttpController.h>

namespace semesta::controllers {

class MasterController : public drogon::HttpController<MasterController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(MasterController::dashboard, "/api/dashboard", drogon::Get);
    ADD_METHOD_TO(MasterController::listAkun, "/api/master/akun", drogon::Get);
    ADD_METHOD_TO(MasterController::listVendors, "/api/master/vendors", drogon::Get);
    ADD_METHOD_TO(MasterController::listCustomers, "/api/master/customers", drogon::Get);
    ADD_METHOD_TO(MasterController::listItems, "/api/master/items", drogon::Get);
    ADD_METHOD_TO(MasterController::listAset, "/api/master/aset", drogon::Get);
    ADD_METHOD_TO(MasterController::listKaryawan, "/api/master/karyawan", drogon::Get);
    ADD_METHOD_TO(MasterController::listMappingAkun, "/api/master/mapping-akun", drogon::Get);
    METHOD_LIST_END

    void dashboard(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listAkun(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listVendors(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listCustomers(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listItems(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listAset(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listKaryawan(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
    void listMappingAkun(const drogon::HttpRequestPtr& req, std::function<void(const drogon::HttpResponsePtr&)>&& cb);
};

} // namespace semesta::controllers

