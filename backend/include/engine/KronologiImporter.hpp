#pragma once

#include <drogon/drogon.h>
#include <string>

namespace semesta::service {

/**
 * @brief Mengimpor 56 kejadian kronologi (Sep - Nov 2026) beserta koreksi Bab 10,
 * asumsi U-16, dan layer stok awal demo dalam "mode impor laporan" sehingga
 * saldo akhir cocok dengan Uji Penerimaan Bab 12 dan transaksi baru via UI
 * dapat langsung menjalankan engine FIFO / Selective / Moving Average.
 */
class KronologiImporter {
public:
    struct ImportResult {
        bool success = false;
        int journals_posted = 0;
        std::string message;
    };

    static ImportResult importAll(const drogon::orm::DbClientPtr& db,
                                  const std::string& executedBy = "acc");
};

} // namespace semesta::service

