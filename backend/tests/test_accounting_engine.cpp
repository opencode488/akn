#include <gtest/gtest.h>
#include "engine/AccountingEngine.hpp"
#include "engine/PasswordHasher.hpp"

using namespace semesta::engine;

// Uji Kasus 1: Pelunasan C-01 hari ke-8 pokok 22.000.000 -> diskon 440.000, kas 21.560.000
TEST(PelunasanPiutangTest, C01HariKe8Diskon2Persen) {
    auto res = AccountingEngine::prosesPelunasanPiutang(
        Role::CASHIER,
        PeriodeStatus::OPEN,
        "TERKIRIM",
        "2/10,n/30",
        "2026-09-13",
        "2026-10-13",
        "2026-09-21",
        22000000,
        22000000
    );
    ASSERT_TRUE(res.success) << res.message;
    EXPECT_EQ(res.http_status, 201);
    EXPECT_EQ(res.selisih_hari, 8);
    EXPECT_EQ(res.diskon, 440000);
    EXPECT_EQ(res.denda, 0);
    EXPECT_EQ(res.kas_diterima, 21560000);
    EXPECT_EQ(res.sisa_ar_baru, 0);
    EXPECT_EQ(res.status_baru, "LUNAS");
    EXPECT_EQ(res.kode_event, "EVT_BKM_DISKON");

    int64_t dr = 0, cr = 0;
    std::string err;
    EXPECT_TRUE(AccountingEngine::validateJurnalBalance(res.jurnal, dr, cr, err));
    EXPECT_EQ(dr, 22000000);
    EXPECT_EQ(cr, 22000000);
}

// Uji Kasus 2: Pelunasan C-04 hari ke-34 pokok 20.000.000 -> denda 300.000, kas 20.300.000, tanpa diskon
TEST(PelunasanPiutangTest, C04HariKe34Denda1Kom5PersenTanpaDiskon) {
    auto res = AccountingEngine::prosesPelunasanPiutang(
        Role::CASHIER,
        PeriodeStatus::OPEN,
        "TERKIRIM",
        "2/10,n/30",
        "2026-09-14",
        "2026-10-14",
        "2026-10-18",
        20000000,
        20000000
    );
    ASSERT_TRUE(res.success) << res.message;
    EXPECT_EQ(res.selisih_hari, 34);
    EXPECT_EQ(res.hari_terlambat, 4);
    EXPECT_EQ(res.diskon, 0);
    EXPECT_EQ(res.denda, 300000);
    EXPECT_EQ(res.kas_diterima, 20300000);
    EXPECT_EQ(res.sisa_ar_baru, 0);
    EXPECT_EQ(res.status_baru, "LUNAS");
    EXPECT_EQ(res.kode_event, "EVT_BKM_DENDA");

    int64_t dr = 0, cr = 0;
    std::string err;
    EXPECT_TRUE(AccountingEngine::validateJurnalBalance(res.jurnal, dr, cr, err));
    EXPECT_EQ(dr, 20300000);
    EXPECT_EQ(cr, 20300000);
}

// Pelunasan sebagian dalam masa diskon -> tidak dapat diskon, status PARSIAL
TEST(PelunasanPiutangTest, ParsialDalamMasaDiskonTidakDapatDiskon) {
    auto res = AccountingEngine::prosesPelunasanPiutang(
        Role::CASHIER,
        PeriodeStatus::OPEN,
        "TERKIRIM",
        "2/10,n/30",
        "2026-11-09",
        "2026-12-09",
        "2026-11-12",
        18000000,
        10000000
    );
    ASSERT_TRUE(res.success);
    EXPECT_EQ(res.diskon, 0);
    EXPECT_EQ(res.denda, 0);
    EXPECT_EQ(res.kas_diterima, 10000000);
    EXPECT_EQ(res.sisa_ar_baru, 8000000);
    EXPECT_EQ(res.status_baru, "PARSIAL");
    EXPECT_EQ(res.kode_event, "EVT_BKM_PARSIAL");
}

// Uji Kasus 3: FIFO dua layer: jual melebihi layer pertama -> HPP campuran dua harga, qty_sisa layer pertama = 0
TEST(HppEngineTest, FifoDuaLayerCampuran) {
    std::vector<StockLayer> layers = {
        {1, 6, "2026-09-08", 40, 88000, "FIFO-1"},
        {2, 6, "2026-10-04", 30, 90000, "FIFO-2"}
    };
    auto res = AccountingEngine::hitungHppPersediaan(
        Role::SALES,
        PeriodeStatus::OPEN,
        6,
        MetodeValuasi::FIFO,
        55,
        "",
        layers
    );
    ASSERT_TRUE(res.success) << res.message;
    // 40 * 88.000 (3.520.000) + 15 * 90.000 (1.350.000) = 4.870.000
    EXPECT_EQ(res.total_hpp, 4870000);
    ASSERT_EQ(res.updated_layers.size(), 2u);
    EXPECT_EQ(res.updated_layers[0].qty_sisa, 0);
    EXPECT_EQ(res.updated_layers[1].qty_sisa, 15);
    ASSERT_EQ(res.consumed.size(), 2u);
    EXPECT_EQ(res.consumed[0].qty_taken, 40);
    EXPECT_EQ(res.consumed[1].qty_taken, 15);
}

TEST(HppEngineTest, SelectiveCostingBatch) {
    std::vector<StockLayer> layers = {
        {10, 1, "2026-09-08", 20, 250000, "BATCH-A1-01"},
        {11, 1, "2026-11-02", 15, 260000, "BATCH-A1-02"}
    };
    auto res = AccountingEngine::hitungHppPersediaan(
        Role::CASHIER,
        PeriodeStatus::OPEN,
        1,
        MetodeValuasi::SELECTIVE,
        10,
        "BATCH-A1-02",
        layers
    );
    ASSERT_TRUE(res.success) << res.message;
    EXPECT_EQ(res.total_hpp, 2600000);
    EXPECT_EQ(res.updated_layers[0].qty_sisa, 20);
    EXPECT_EQ(res.updated_layers[1].qty_sisa, 5);
}

TEST(HppEngineTest, MovingAverageUpdateDanJual) {
    // Saldo awal: 100 unit @ 80.000 = 8.000.000; beli 100 unit @ 90.000 = 9.000.000
    // Rata-rata baru = 17.000.000 / 200 = 85.000
    int64_t avgBaru = AccountingEngine::hitungMovingAvgSetelahBeli(8000000, 100, 9000000, 100);
    EXPECT_EQ(avgBaru, 85000);

    std::vector<StockLayer> layers = {
        {20, 13, "2026-09-08", 200, 85000, "AVG"}
    };
    auto res = AccountingEngine::hitungHppPersediaan(
        Role::SALES,
        PeriodeStatus::OPEN,
        13,
        MetodeValuasi::MOVING_AVERAGE,
        20,
        "",
        layers,
        17000000,
        200
    );
    ASSERT_TRUE(res.success);
    EXPECT_EQ(res.total_hpp, 1700000);
    EXPECT_EQ(res.unit_hpp_avg, 85000);
}

// Uji Kasus 4: Validasi jurnal tak seimbang ditolak
TEST(JurnalEngineTest, JurnalTakSeimbangDitolak) {
    std::vector<JurnalLine> lines = {
        {"1.1.1.01", "Kas dan Bank", 1000000, 0, "Debit 1 jt"},
        {"4.1.1.01", "Penjualan", 0, 900000, "Kredit 900 rb"}
    };
    int64_t dr = 0, cr = 0;
    std::string err;
    EXPECT_FALSE(AccountingEngine::validateJurnalBalance(lines, dr, cr, err));
    EXPECT_NE(err.find("tidak seimbang"), std::string::npos);
}

// Uji Kasus 5: Setelah periode CLOSED -> transaksi ditolak (403)
TEST(PeriodeLockTest, TransaksiDitolakSaatPeriodeClosed) {
    std::vector<StockLayer> layers = {{1, 6, "2026-09-08", 50, 90000, "FIFO-1"}};
    auto hppRes = AccountingEngine::hitungHppPersediaan(
        Role::SALES, PeriodeStatus::CLOSED, 6, MetodeValuasi::FIFO, 5, "", layers
    );
    EXPECT_FALSE(hppRes.success);
    EXPECT_EQ(hppRes.http_status, 403);

    auto bkmRes = AccountingEngine::prosesPelunasanPiutang(
        Role::CASHIER, PeriodeStatus::CLOSED, "TERKIRIM", "n/30",
        "2026-11-10", "2026-12-10", "2026-11-20", 10000000, 10000000
    );
    EXPECT_FALSE(bkmRes.success);
    EXPECT_EQ(bkmRes.http_status, 403);
}

// Uji Kasus 6: RBAC (CASHIER bisa cash sales; SALES tidak bisa BKM; HR hanya payroll)
TEST(RbacTest, MatrixHakAksesSesuaiKebijakan) {
    EXPECT_TRUE(AccountingEngine::hasPermission(Role::CASHIER, Permission::SALES_CREATE_CASH));
    EXPECT_TRUE(AccountingEngine::hasPermission(Role::CASHIER, Permission::AR_CREATE_BKM));
    EXPECT_TRUE(AccountingEngine::hasPermission(Role::CASHIER, Permission::PURCH_EXECUTE_BKK));
    EXPECT_FALSE(AccountingEngine::hasPermission(Role::CASHIER, Permission::REPORT_FULL_ACCESS));

    EXPECT_FALSE(AccountingEngine::hasPermission(Role::SALES, Permission::AR_CREATE_BKM));
    EXPECT_TRUE(AccountingEngine::hasPermission(Role::SALES, Permission::SALES_CREATE_SO));
    EXPECT_TRUE(AccountingEngine::hasPermission(Role::SALES, Permission::STOCK_CREATE_SPK));

    EXPECT_TRUE(AccountingEngine::hasPermission(Role::HR, Permission::PAYROLL_INPUT_JAM));
    EXPECT_FALSE(AccountingEngine::hasPermission(Role::HR, Permission::PURCH_CREATE_READ));
    EXPECT_FALSE(AccountingEngine::hasPermission(Role::HR, Permission::SALES_CREATE_SO));
    EXPECT_FALSE(AccountingEngine::hasPermission(Role::HR, Permission::AR_CREATE_BKM));
    EXPECT_FALSE(AccountingEngine::hasPermission(Role::HR, Permission::REPORT_FULL_ACCESS));

    // SALES tidak bisa panggil BKM
    auto bkmBySales = AccountingEngine::prosesPelunasanPiutang(
        Role::SALES, PeriodeStatus::OPEN, "TERKIRIM", "n/30",
        "2026-11-10", "2026-12-10", "2026-11-15", 10000000, 10000000
    );
    EXPECT_FALSE(bkmBySales.success);
    EXPECT_EQ(bkmBySales.http_status, 403);
}

// Uji Aging Piutang per 30 Nov 2026 sesuai Koreksi Bab 10.3 -> Rp 1.497.000
TEST(AgingPiutangTest, HitungCadanganSesuaiKoreksi1497000) {
    std::vector<OpenInvoice> open = {
        {1, "FJ-J12", "C-08", "SMK Muhammadiyah 02 Solo", "2026-10-14", "2026-10-14", 21500000}, // Wait jatuh tempo 13 Nov!
    };
    // Let's use exact due dates: 14 Okt + 30 hari = 13 Nov 2026
    open = {
        {1, "FJ-J12", "C-08", "SMK Muhammadiyah 02 Solo", "2026-10-14", "2026-11-13", 21500000},
        {2, "FJ-J13", "C-10", "Toko Ritel Langkah Maju Klaten", "2026-10-14", "2026-11-13", 18000000},
        {3, "FJ-J18", "C-07", "Yayasan Pelita Harapan & Mitra", "2026-11-09", "2026-12-09", 18000000},
        {4, "FJ-J19", "C-11", "SDIT Nur Hidayah, Laris & Assalam", "2026-11-10", "2026-12-10", 15000000},
        {5, "FJ-J20", "C-14", "Gaya Baru, Disdik, Pemkot, SMAK, Klewer", "2026-11-10", "2026-12-10", 14000000},
    };
    auto ag = AccountingEngine::hitungAgingPiutang(open, "2026-11-30");
    EXPECT_EQ(ag.total_piutang, 86500000);
    EXPECT_EQ(ag.total_belum_jt, 47000000);
    EXPECT_EQ(ag.total_menunggak_1_30, 39500000);
    EXPECT_EQ(ag.cadangan_belum_jt, 470000);
    EXPECT_EQ(ag.cadangan_menunggak, 1027000);
    EXPECT_EQ(ag.total_cadangan, 1497000);
    EXPECT_EQ(ag.items[0].hari_terlambat, 17);
}

// Uji AJP Penyusutan, Deplesi, Amortisasi, Asuransi, Bunga (Bab 3.8 & 10.7)
TEST(AjpCalculationTest, DefaultDanAlternatifOverhaul) {
    AjpParams p;
    auto c = AccountingEngine::hitungAjpAkhirPeriode(p);
    EXPECT_EQ(c.depresiasi_gedung, 3000000);
    EXPECT_EQ(c.depresiasi_mesin, 3000000);
    EXPECT_EQ(c.depresiasi_kendaraan, 12000000);
    EXPECT_EQ(c.total_depresiasi, 18000000);
    EXPECT_EQ(c.deplesi_sda, 2000000);
    EXPECT_EQ(c.amortisasi_merek, 1500000);
    EXPECT_EQ(c.beban_asuransi, 1500000);
    EXPECT_EQ(c.total_beban_bunga, 7500000);
    EXPECT_EQ(c.reklasifikasi_bank, 40000000);

    // Cek catatan Bab 10.7: jika dasar mesin = 72.000.000 -> 3.720.000
    p.dasar_penyusutan_mesin = 72000000;
    auto cOverhaul = AccountingEngine::hitungAjpAkhirPeriode(p);
    EXPECT_EQ(cOverhaul.depresiasi_mesin, 3720000);
}

// Uji Kalkulator Oportunitas Diskon 2/10, n/30 (~36.7%)
TEST(OportunitasDiskonTest, Evaluasi2Per10Net30) {
    auto r = AccountingEngine::hitungOportunitasDiskon(2.0, 10, 30, 12.0);
    EXPECT_NEAR(r.biaya_efektif_360_pct, 36.73, 0.05);
    EXPECT_TRUE(r.ambil_diskon);
}

// Uji Password Hasher
TEST(SecurityTest, HashDanVerifikasiPassword) {
    std::string h = PasswordHasher::hashPassword("password123");
    EXPECT_TRUE(PasswordHasher::verifyPassword("password123", h));
    EXPECT_FALSE(PasswordHasher::verifyPassword("salah", h));
    EXPECT_TRUE(PasswordHasher::verifyPassword(
        "password123",
        "sha256$sb2026_acc$686dfb0a3a98aaac76b7e1eeaaf75176265823e205db60a47cd6f095455509ff"
    ));
}

