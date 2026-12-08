#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace semesta::engine {

enum class Role {
    PURCH,
    SALES,
    WH,
    CASHIER,
    ACC,
    HR,
    UNKNOWN
};

enum class Permission {
    PURCH_CREATE_READ,
    PURCH_APPROVE_LPB,
    PURCH_EXECUTE_BKK,
    SALES_CREATE_SO,
    SALES_CREATE_CASH,
    SALES_APPROVE_SJ,
    AR_READ,
    AR_CREATE_BKM,
    AR_APPROVE_HAPUS,
    STOCK_READ_ROP,
    STOCK_CREATE_SPK,
    STOCK_UPDATE_OPNAME,
    STOCK_APPROVE_OPNAME,
    PAYROLL_INPUT_JAM,
    PAYROLL_POST_JURNAL,
    REPORT_FULL_ACCESS
};

enum class PeriodeStatus {
    OPEN,
    CLOSED
};

enum class MetodeValuasi {
    SELECTIVE,
    FIFO,
    MOVING_AVERAGE
};

struct StockLayer {
    int64_t layer_id = 0;
    int64_t sku_id = 0;
    std::string tgl_masuk;
    int qty_sisa = 0;
    int64_t harga_pokok = 0;
    std::string batch_seri;
};

struct JurnalLine {
    std::string kode_akun;
    std::string nama_akun;
    int64_t debit = 0;
    int64_t kredit = 0;
    std::string uraian;
};

struct HppResult {
    bool success = false;
    int http_status = 200;
    std::string message;
    int64_t total_hpp = 0;
    int64_t unit_hpp_avg = 0;
    std::vector<StockLayer> updated_layers;
    struct ConsumedLayer {
        int64_t layer_id = 0;
        int qty_taken = 0;
        int64_t harga_pokok = 0;
        std::string batch_seri;
    };
    std::vector<ConsumedLayer> consumed;
};

struct PelunasanPiutangResult {
    bool success = false;
    int http_status = 200;
    std::string message;
    int selisih_hari = 0;
    int hari_terlambat = 0;
    int64_t pokok_bayar = 0;
    int64_t diskon = 0;
    int64_t denda = 0;
    int64_t kas_diterima = 0;
    int64_t sisa_ar_baru = 0;
    std::string status_baru;
    std::string kode_event;
    std::vector<JurnalLine> jurnal;
};

struct PelunasanUtangResult {
    bool success = false;
    int http_status = 200;
    std::string message;
    int selisih_hari = 0;
    int hari_terlambat = 0;
    int64_t pokok_bayar = 0;
    int64_t diskon = 0;
    int64_t denda = 0;
    int64_t kas_dibayar = 0;
    int64_t sisa_ap_baru = 0;
    std::string status_baru;
    std::string kode_event;
    std::vector<JurnalLine> jurnal;
};

struct OpenInvoice {
    int64_t trx_id = 0;
    std::string no_faktur;
    std::string kode_customer;
    std::string nama_customer;
    std::string tanggal;
    std::string jatuh_tempo;
    int64_t sisa_piutang = 0;
};

struct AgingBucketItem {
    std::string no_faktur;
    std::string customer;
    std::string tanggal;
    std::string jatuh_tempo;
    int hari_terlambat = 0;
    std::string kategori;
    int64_t sisa_piutang = 0;
    double tarif_pct = 0.0;
    int64_t cadangan = 0;
};

struct AgingSummary {
    int64_t total_belum_jt = 0;
    int64_t total_menunggak_1_30 = 0;
    int64_t total_menunggak_gt_30 = 0;
    int64_t total_piutang = 0;
    int64_t cadangan_belum_jt = 0;
    int64_t cadangan_menunggak = 0;
    int64_t total_cadangan = 0;
    std::vector<AgingBucketItem> items;
};

struct OportunitasDiskonResult {
    double diskon_pct = 2.0;
    int discount_days = 10;
    int net_days = 30;
    double biaya_efektif_360_pct = 0.0;
    double biaya_efektif_365_pct = 0.0;
    double biaya_modal_pct = 12.0;
    bool ambil_diskon = true;
    std::string rekomendasi;
};

struct AjpParams {
    int jam_mesin_pakai = 600;
    int64_t dasar_penyusutan_mesin = 60000000;
    int64_t residu_mesin = 10000000;
    int64_t kapasitas_mesin_jam = 10000;

    int64_t gedung_cost = 300000000;
    int64_t gedung_residu = 60000000;
    int gedung_umur_thn = 20;

    int64_t kendaraan_cost = 120000000;
    int kendaraan_umur_thn = 5;

    int64_t sda_cost = 40000000;
    int64_t sda_kapasitas_kg = 20000;
    int64_t sda_realisasi_kg = 1000;

    int64_t merek_cost = 30000000;
    int merek_umur_thn = 5;

    int64_t asuransi_premi = 18000000;
    int asuransi_bulan_total = 36;
    int periode_bulan = 3;

    int64_t utang_bank_pokok = 200000000;
    double bunga_bank_pct = 12.0;
    int64_t utang_obligasi_pokok = 100000000;
    double bunga_obligasi_pct = 9.0;
    int obligasi_bulan = 2;

    int64_t reklasifikasi_utang_bank = 40000000;
};

struct AjpCalculation {
    int64_t depresiasi_gedung = 0;
    int64_t depresiasi_mesin = 0;
    int64_t depresiasi_kendaraan = 0;
    int64_t total_depresiasi = 0;
    int64_t deplesi_sda = 0;
    int64_t amortisasi_merek = 0;
    int64_t beban_asuransi = 0;
    int64_t beban_bunga_bank = 0;
    int64_t beban_bunga_obligasi = 0;
    int64_t total_beban_bunga = 0;
    int64_t reklasifikasi_bank = 0;
};

} // namespace semesta::engine

