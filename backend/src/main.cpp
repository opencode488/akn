#include "engine/KronologiImporter.hpp"

#include <drogon/drogon.h>
#include <drogon/version.h>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <json/json.h>

namespace fs = std::filesystem;

static std::string findConfigPath(int argc, char* argv[]) {
    for (int i = 1; i + 1 < argc; ++i) {
        if (std::string(argv[i]) == "--config") {
            return argv[i + 1];
        }
    }
    const char* candidates[] = {"config.json", "../config.json", "../../config.json", "../../../config.json"};
    for (const char* c : candidates) {
        if (fs::exists(c)) return c;
    }
    return "config.json";
}

static std::string resolveStaticDir(const std::string& rawDir, const fs::path& configDir) {
    fs::path p(rawDir);
    if (p.is_absolute() && fs::exists(p)) return p.string();
    if (fs::exists(p)) return fs::weakly_canonical(p).string();
    fs::path relToCfg = configDir / p;
    if (fs::exists(relToCfg)) return fs::weakly_canonical(relToCfg).string();
    const char* fallbacks[] = {"./frontend/dist", "../frontend/dist", "../../frontend/dist", "../../../frontend/dist"};
    for (const char* fb : fallbacks) {
        if (fs::exists(fb)) return fs::weakly_canonical(fb).string();
    }
    return rawDir;
}

int main(int argc, char* argv[]) {
    bool seedKronologi = false;
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--seed-kronologi") {
            seedKronologi = true;
        }
    }

    std::string cfgPath = findConfigPath(argc, argv);
    if (!fs::exists(cfgPath)) {
        std::cerr << "[ERROR] File konfigurasi tidak ditemukan: " << cfgPath
                  << " (salin config.json.example menjadi config.json)\n";
        return 1;
    }

    Json::Value cfg;
    {
        std::ifstream ifs(cfgPath);
        Json::CharReaderBuilder rb;
        std::string errs;
        if (!Json::parseFromStream(rb, ifs, &cfg, &errs)) {
            std::cerr << "[ERROR] Gagal parsing config.json: " << errs << "\n";
            return 1;
        }
    }

    const auto& dbCfg = cfg["db"];
    const auto& srvCfg = cfg["server"];

    std::string dbHost = dbCfg.get("host", "127.0.0.1").asString();
    unsigned short dbPort = static_cast<unsigned short>(dbCfg.get("port", 3306).asUInt());
    std::string dbUser = dbCfg.get("user", "root").asString();
    std::string dbPass = dbCfg.get("password", "").asString();
    std::string dbName = dbCfg.get("database", "semesta_berbicara").asString();
    size_t dbConnNum = dbCfg.get("connection_number", 4).asUInt();

    if (seedKronologi) {
        std::string connStr = "host=" + dbHost + " port=" + std::to_string(dbPort) +
                              " dbname=" + dbName + " user=" + dbUser +
                              " password='" + dbPass + "' client_encoding=utf8mb4";
        auto client = drogon::orm::DbClient::newMysqlClient(connStr, 2);
        // Tunggu sebentar hingga koneksi DB siap
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        auto res = semesta::service::KronologiImporter::importAll(client, "SYSTEM_SEED");
        std::cout << (res.success ? "[OK] " : "[GAGAL] ") << res.message
                  << " (Jurnal diposting: " << res.journals_posted << ")\n";
        return res.success ? 0 : 1;
    }

    std::string srvHost = srvCfg.get("host", "0.0.0.0").asString();
    unsigned short srvPort = static_cast<unsigned short>(srvCfg.get("port", 8080).asUInt());
    size_t threads = srvCfg.get("threads", 4).asUInt();
    fs::path cfgDir = fs::weakly_canonical(fs::path(cfgPath)).parent_path();
    std::string staticDir = resolveStaticDir(srvCfg.get("static_dir", "./frontend/dist").asString(), cfgDir);

    std::cout << "=========================================================\n"
              << " Sistem Informasi Akuntansi EMKM - PT RUPA TAPAK\n"
              << " Server : http://localhost:" << srvPort << "\n"
              << " DB     : " << dbHost << ":" << dbPort << "/" << dbName << "\n"
              << " Static : " << staticDir << "\n"
              << "=========================================================\n";

    auto& app = drogon::app();
#if (MAJOR > 1) || (MAJOR == 1 && MINOR >= 9)
    drogon::orm::MysqlConfig mysqlCfg;
    mysqlCfg.host = dbHost;
    mysqlCfg.port = dbPort;
    mysqlCfg.databaseName = dbName;
    mysqlCfg.username = dbUser;
    mysqlCfg.password = dbPass;
    mysqlCfg.connectionNumber = dbConnNum;
    mysqlCfg.name = "default";
    mysqlCfg.isFast = false;
    mysqlCfg.characterSet = "utf8mb4";
    mysqlCfg.timeout = 15.0;
    app.addDbClient(mysqlCfg);
#else
    app.createDbClient("mysql", dbHost, dbPort, dbName, dbUser, dbPass, dbConnNum, "", "default", false, "utf8mb4");
#endif
    app.addListener(srvHost, srvPort);
    app.setThreadNum(threads);
    app.setLogLevel(trantor::Logger::kInfo);

    if (fs::exists(staticDir)) {
        app.setDocumentRoot(staticDir);
        app.setHomePage("index.html");
        app.setFileTypes({"html", "js", "css", "svg", "png", "ico", "woff", "woff2", "json", "map"});
    }

    // SPA Fallback untuk route frontend selain /api/* dan selain berkas statis
    app.registerSyncAdvice([staticDir](const drogon::HttpRequestPtr& req) -> drogon::HttpResponsePtr {
        const std::string& p = req->path();
        if (p.rfind("/api/", 0) == 0 || p == "/") {
            return nullptr;
        }
        if (p.find("..") != std::string::npos) {
            return nullptr;
        }
        fs::path candidate = fs::path(staticDir) / p.substr(1);
        if (fs::exists(candidate) && fs::is_regular_file(candidate)) {
            return nullptr;
        }
        fs::path indexPath = fs::path(staticDir) / "index.html";
        if (fs::exists(indexPath)) {
            auto fileResp = drogon::HttpResponse::newFileResponse(indexPath.string());
            fileResp->setStatusCode(drogon::k200OK);
            fileResp->setContentTypeCode(drogon::CT_TEXT_HTML);
            return fileResp;
        }
        return nullptr;
    });

    app.run();
    return 0;
}
