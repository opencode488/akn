#include "engine/KronologiImporter.hpp"
#include "engine/DbJournalService.hpp"

#include <cstdio>
#include <stdexcept>
#include <vector>

namespace semesta::service {

using engine::JurnalLine;

KronologiImporter::ImportResult KronologiImporter::importAll(
    const drogon::orm::DbClientPtr& db,
    const std::string& executedBy
) {
    ImportResult result;
    auto trans = db->newTransaction();
    try {
        // Bersihkan tabel transaksional agar impor bersifat idempoten
        const char* tablesToClear[] = {
            "tb_arsip_laporan",
            "tb_spp_draft",
            "tb_jurnal_penyesuaian",
            "tb_jurnal_detail",
            "tb_jurnal_umum",
            "tb_ekuitas",
            "tb_utang_gaji",
            "tb_penggajian",
            "tb_absensi_jam_kerja",
            "tb_stock_opname",
            "tb_produksi_reparasi",
            "tb_kas_kecil",
            "tb_aset_tetap",
            "tb_pelunasan",
            "tb_retur",
            "tb_hpp",
            "tb_penjualan_detail",
            "tb_penjualan",
            "tb_pembelian_detail",
            "tb_pembelian",
            "tb_kartu_stok_detail",
            "tb_stok_layer"
        };
        for (const char* tbl : tablesToClear) {
            trans->execSqlSync(std::string("DELETE FROM ") + tbl);
        }

        // Pastikan periode 1 berstatus OPEN saat impor
        trans->execSqlSync(
            "UPDATE tb_periode SET status_periode = 'OPEN', closed_by = NULL, closed_at = NULL WHERE periode_id = 1"
        );
        trans->execSqlSync("UPDATE tb_item SET stok_total = 0, nilai_total = 0");

        const int64_t P = 1;
        int jCount = 0;

        auto postJ = [&](const std::string& tgl,
                         const std::string& noBukti,
                         const std::string& evt,
                         const std::string& sumber,
                         int64_t refId,
                         const std::string& ket,
                         const std::vector<JurnalLine>& lines) -> int64_t {
            ++jCount;
            return DbJournalService::postJournalInTx(
                trans, P, tgl, noBukti, evt, sumber, refId, ket, lines, executedBy
            );
        };

        auto addEkuitas = [&](const std::string& bukti, const std::string& tgl,
                              const std::string& jenis, int64_t nominal, const std::string& ket) -> int64_t {
            auto r = trans->execSqlSync(
                "INSERT INTO tb_ekuitas (no_bukti, tanggal, jenis, nominal, keterangan, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?)",
                bukti, tgl, jenis, nominal, ket, executedBy
            );
            return static_cast<int64_t>(r.insertId());
        };

        auto addPembelian = [&](const std::string& noPo, const std::string& noFak, const std::string& noLpb,
                                int64_t vendorId, const std::string& tgl, const std::string& jt,
                                const std::string& termin, const std::string& jenis, const std::string& status,
                                int64_t subtotal, int64_t retur, int64_t diskon, int64_t denda,
                                int64_t totalNeto, int64_t sisaUtang, const std::string& ket,
                                const std::string& akunTujuan, int64_t skuId = 0) -> int64_t {
            drogon::orm::Result r = (vendorId > 0)
                ? trans->execSqlSync(
                    "INSERT INTO tb_pembelian (no_po, no_faktur, no_lpb, periode_id, partner_id, tanggal, jatuh_tempo, "
                    "termin, jenis_beli, status_dok, subtotal, retur_total, diskon_didapat, denda_dibayar, total_neto, "
                    "sisa_utang, keterangan, is_historical, created_by) "
                    "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1, ?)",
                    noPo, noFak, noLpb, P, vendorId, tgl, jt, termin, jenis, status,
                    subtotal, retur, diskon, denda, totalNeto, sisaUtang, ket, executedBy)
                : trans->execSqlSync(
                    "INSERT INTO tb_pembelian (no_po, no_faktur, no_lpb, periode_id, partner_id, tanggal, jatuh_tempo, "
                    "termin, jenis_beli, status_dok, subtotal, retur_total, diskon_didapat, denda_dibayar, total_neto, "
                    "sisa_utang, keterangan, is_historical, created_by) "
                    "VALUES (?, ?, ?, ?, NULL, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1, ?)",
                    noPo, noFak, noLpb, P, tgl, jt, termin, jenis, status,
                    subtotal, retur, diskon, denda, totalNeto, sisaUtang, ket, executedBy);
            int64_t trxId = static_cast<int64_t>(r.insertId());
            if (skuId > 0) {
                trans->execSqlSync(
                    "INSERT INTO tb_pembelian_detail (trx_id, sku_id, kode_akun_tujuan, deskripsi, qty, harga_satuan, subtotal, created_by) "
                    "VALUES (?, ?, ?, ?, 1, ?, ?, ?)",
                    trxId, skuId, akunTujuan, ket, subtotal, subtotal, executedBy
                );
            } else {
                trans->execSqlSync(
                    "INSERT INTO tb_pembelian_detail (trx_id, sku_id, kode_akun_tujuan, deskripsi, qty, harga_satuan, subtotal, created_by) "
                    "VALUES (?, NULL, ?, ?, 1, ?, ?, ?)",
                    trxId, akunTujuan, ket, subtotal, subtotal, executedBy
                );
            }
            return trxId;
        };

        auto addPenjualan = [&](const std::string& noSo, const std::string& noFak, const std::string& noSj,
                                int64_t custId, const std::string& tgl, const std::string& jt,
                                const std::string& termin, const std::string& jenis, const std::string& status,
                                int64_t subtotal, int64_t retur, int64_t diskon, int64_t denda,
                                int64_t totalNeto, int64_t sisaAr, const std::string& ket,
                                const std::string& akunPers, int64_t hppVal) -> int64_t {
            auto r = trans->execSqlSync(
                "INSERT INTO tb_penjualan (no_so, no_faktur, no_sj, periode_id, partner_id, tanggal, jatuh_tempo, "
                "termin, jenis_jual, status_dok, subtotal, retur_total, diskon_diberikan, denda_diterima, total_neto, "
                "sisa_piutang, keterangan, is_historical, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, 1, ?)",
                noSo, noFak, noSj, P, custId, tgl, jt, termin, jenis, status,
                subtotal, retur, diskon, denda, totalNeto, sisaAr, ket, executedBy
            );
            int64_t trxId = static_cast<int64_t>(r.insertId());
            trans->execSqlSync(
                "INSERT INTO tb_penjualan_detail (trx_id, sku_id, kode_akun_persediaan, deskripsi, qty, harga_jual, subtotal, hpp_total, created_by) "
                "VALUES (?, NULL, ?, ?, 1, ?, ?, ?, ?)",
                trxId, akunPers, ket, subtotal, subtotal, hppVal, executedBy
            );
            return trxId;
        };

        // ====================================================================
        // SEPTEMBER 2026
        // ====================================================================

        // 1. 01 Sep U-01 Modal awal
        int64_t eq1 = addEkuitas("BKM-U01", "2026-09-01", "MODAL_AWAL", 800000000, "U-01 Setoran modal awal pendiri");
        postJ("2026-09-01", "BKM-U01", "EVT_MODAL_SAHAM", "EKUITAS", eq1,
              "U-01 Setoran modal awal pendirian PT RUPA TAPAK",
              {{"1.1.1.01", "Kas dan Bank", 800000000, 0, "Setoran tunai pendiri"},
               {"3.1.1.01", "Modal Saham", 0, 800000000, "Modal saham pendirian"}});

        // 2. 02 Sep U-02 Biaya notaris & perijinan
        int64_t bU02 = addPembelian("PO-U02", "BKK-U02", "LPB-U02", 0, "2026-09-02", "2026-09-02",
                                    "Tunai", "PENDIRIAN", "DIBAYAR", 12000000, 0, 0, 0, 12000000, 0,
                                    "U-02 Biaya jasa notaris & perijinan", "6.1.2.01");
        postJ("2026-09-02", "BKK-U02", "EVT_PENDIRIAN", "PEMBELIAN", bU02,
              "U-02 Pembayaran biaya notaris Rp 7,5jt & izin usaha Rp 4,5jt",
              {{"6.1.2.01", "Beban Notaris", 7500000, 0, "Akta pendirian"},
               {"6.1.2.02", "Beban Perijinan", 4500000, 0, "Izin usaha"},
               {"1.1.1.01", "Kas dan Bank", 0, 12000000, "Pembayaran tunai"}});

        // 3. 03 Sep U-03 Asuransi 3 tahun
        int64_t bU03 = addPembelian("PO-U03", "BKK-U03", "LPB-U03", 0, "2026-09-03", "2026-09-03",
                                    "Tunai", "PENDIRIAN", "DIBAYAR", 18000000, 0, 0, 0, 18000000, 0,
                                    "U-03 Premi asuransi 36 bulan", "1.1.4.02");
        postJ("2026-09-03", "BKK-U03", "EVT_PENDIRIAN", "PEMBELIAN", bU03,
              "U-03 Pelunasan premi asuransi bangunan & persediaan 36 bulan",
              {{"1.1.4.02", "Asuransi Dibayar di Muka", 18000000, 0, "Premi 3 tahun"},
               {"1.1.1.01", "Kas dan Bank", 0, 18000000, "Pembayaran premi"}});

        // 4. 04 Sep U-04 Pembentukan Kas Kecil Imprest
        trans->execSqlSync(
            "INSERT INTO tb_kas_kecil (no_bukti, tanggal, jenis, kode_akun_beban, nominal, keterangan, status_isi_ulang, created_by) "
            "VALUES ('BKK-U04', '2026-09-04', 'PEMBENTUKAN', NULL, 5000000, 'U-04 Pembentukan dana kas kecil Imprest', 'DIISI_ULANG', ?)",
            executedBy
        );
        postJ("2026-09-04", "BKK-U04", "EVT_KK_BENTUK", "KAS_KECIL", 1,
              "U-04 Pembentukan dana Kas Kecil sistem dana tetap (Imprest)",
              {{"1.1.1.02", "Kas Kecil", 5000000, 0, "Pembentukan imprest fund"},
               {"1.1.1.01", "Kas dan Bank", 0, 5000000, "Penarikan dari kas bank"}});

        // 5. 05 Sep U-05 Tanah
        trans->execSqlSync(
            "INSERT INTO tb_aset_tetap (kode_aset, nama_aset, kelompok, kode_akun_aset, kode_akun_akum, tgl_perolehan, "
            "harga_perolehan, nilai_residu, masa_manfaat_tahun, kapasitas_total, metode_penyusutan, akumulasi_tercatat, status_aset, created_by) "
            "VALUES ('AST-01', 'Tanah Lokasi Usaha & Pematangan', 'TANAH', '1.2.1.01', NULL, '2026-09-05', 220000000, 0, 0, 0, 'TIDAK_DISUSUTKAN', 0, 'AKTIF', ?)",
            executedBy
        );
        int64_t bU05 = addPembelian("PO-U05", "BKK-U05", "LPB-U05", 0, "2026-09-05", "2026-09-05",
                                    "Tunai", "ASET", "DIBAYAR", 220000000, 0, 0, 0, 220000000, 0,
                                    "U-05 Pembelian tanah Rp 200jt + pematangan Rp 20jt", "1.2.1.01");
        postJ("2026-09-05", "BKK-U05", "EVT_BELI_ASET", "PEMBELIAN", bU05,
              "U-05 Perolehan Tanah & biaya pengolahan siap pakai",
              {{"1.2.1.01", "Tanah", 220000000, 0, "Beli tanah 200jt + pematangan 20jt"},
               {"1.1.1.01", "Kas dan Bank", 0, 220000000, "Pembayaran tunai"}});

        // 6. 06 Sep U-06 Gedung, Mesin, Kendaraan, Perlengkapan (Kas 290jt + Bank 200jt)
        trans->execSqlSync(
            "INSERT INTO tb_aset_tetap (kode_aset, nama_aset, kelompok, kode_akun_aset, kode_akun_akum, tgl_perolehan, "
            "harga_perolehan, nilai_residu, masa_manfaat_tahun, kapasitas_total, metode_penyusutan, akumulasi_tercatat, status_aset, created_by) VALUES "
            "('AST-02', 'Gedung Toko, Gudang & Ruang Reparasi', 'GEDUNG', '1.2.1.02', '1.2.1.03', '2026-09-06', 300000000, 60000000, 20, 0, 'GARIS_LURUS', 0, 'AKTIF', ?),"
            "('AST-03', 'Peralatan & Mesin Jahit/Bordir Utama', 'PERALATAN', '1.2.1.04', '1.2.1.05', '2026-09-06', 60000000, 10000000, 0, 10000, 'JAM_PEMAKAIAN', 0, 'AKTIF', ?),"
            "('AST-04', 'Kendaraan Distribusi Barang', 'KENDARAAN', '1.2.1.06', '1.2.1.07', '2026-09-06', 120000000, 0, 5, 0, 'SALDO_MENURUN_GANDA', 0, 'AKTIF', ?)",
            executedBy, executedBy, executedBy
        );
        int64_t bU06 = addPembelian("PO-U06", "JB-U06", "LPB-U06", 15, "2026-09-06", "2026-09-06",
                                    "Kredit Bank", "ASET", "DIBAYAR", 490000000, 0, 0, 0, 490000000, 0,
                                    "U-06 Pengadaan Gedung, Mesin, Kendaraan & Perlengkapan", "1.2.1.02");
        postJ("2026-09-06", "JB-U06", "EVT_BELI_ASET", "PEMBELIAN", bU06,
              "U-06 Gedung, Mesin, Kendaraan & Perlengkapan (Kas 290jt + Utang Bank 200jt)",
              {{"1.2.1.02", "Gedung dan Bangunan", 300000000, 0, "V-15 Bangun Karya Konstruksi"},
               {"1.2.1.04", "Peralatan dan Mesin Jahit/Bordir", 60000000, 0, "V-13 Mesin Jahit Industri Solo"},
               {"1.2.1.06", "Kendaraan", 120000000, 0, "V-14 Otomotif Niaga Java"},
               {"1.1.4.01", "Perlengkapan Toko & Reparasi", 10000000, 0, "V-11 & V-12 Sol, Lem & Benang"},
               {"1.1.1.01", "Kas dan Bank", 0, 290000000, "Pembayaran tunai sebagian"},
               {"2.2.1.01", "Utang Bank", 0, 200000000, "Fasilitas kredit bank 12%/thn"}});

        // 7. 07 Sep U-07 SDA & Merek/Lisensi
        trans->execSqlSync(
            "INSERT INTO tb_aset_tetap (kode_aset, nama_aset, kelompok, kode_akun_aset, kode_akun_akum, tgl_perolehan, "
            "harga_perolehan, nilai_residu, masa_manfaat_tahun, kapasitas_total, metode_penyusutan, akumulasi_tercatat, status_aset, created_by) VALUES "
            "('AST-05', 'Hak Lahan Karet Merapi', 'SDA', '1.2.2.01', '1.2.2.02', '2026-09-07', 40000000, 0, 0, 20000, 'UNIT_PRODUKSI', 0, 'AKTIF', ?),"
            "('AST-06', 'Hak Merek Dagang & Lisensi Software', 'MEREK', '1.2.3.01', '1.2.3.02', '2026-09-07', 30000000, 0, 5, 0, 'AMORTISASI_GL', 0, 'AKTIF', ?)",
            executedBy, executedBy
        );
        int64_t bU07 = addPembelian("PO-U07", "BKK-U07", "LPB-U07", 16, "2026-09-07", "2026-09-07",
                                    "Tunai", "ASET", "DIBAYAR", 70000000, 0, 0, 0, 70000000, 0,
                                    "U-07 Pengakuan SDA & Hak Merek/Lisensi", "1.2.2.01");
        postJ("2026-09-07", "BKK-U07", "EVT_SDA_MEREK", "PEMBELIAN", bU07,
              "U-07 Perolehan SDA lahan karet Rp 40jt & Merek/Lisensi Rp 30jt",
              {{"1.2.2.01", "Sumber Daya Alam", 40000000, 0, "V-16 Perkebunan Karet Merapi"},
               {"1.2.3.01", "Hak Merek Dagang dan Lisensi", 30000000, 0, "V-17 Digital Software Akuntansi"},
               {"1.1.1.01", "Kas dan Bank", 0, 70000000, "Pembayaran tunai"}});

        // 8. 08 Sep P-01 V-01 25jt (2/10,n/30)
        int64_t p01 = addPembelian("PO-P01", "FB-P01", "LPB-P01", 1, "2026-09-08", "2026-10-08",
                                   "2/10,n/30", "KREDIT", "DITERIMA", 25000000, 0, 0, 0, 25000000, 25000000,
                                   "P-01 Sepatu Pantofel Pria & Wanita (SKU-01,02)", "1.1.3.01", 1);
        postJ("2026-09-08", "JB-P01", "EVT_PO_KREDIT", "PEMBELIAN", p01,
              "P-01 Pembelian kredit SKU-01 & SKU-02 dari V-01",
              {{"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 25000000, 0, "Selective Costing"},
               {"2.1.1.01", "Utang Dagang", 0, 25000000, "V-01 2/10,n/30"}});

        // 9. 08 Sep P-02 V-02 20jt (2/10,n/30) -> nanti retur 3,2jt (P-06), sisa 16,8jt
        int64_t p02 = addPembelian("PO-P02", "FB-P02", "LPB-P02", 2, "2026-09-08", "2026-10-08",
                                   "2/10,n/30", "KREDIT", "DITERIMA", 20000000, 3200000, 0, 0, 16800000, 16800000,
                                   "P-02 Sepatu Boots, Loafer, Paskibra (SKU-03..05)", "1.1.3.01", 3);
        postJ("2026-09-08", "JB-P02", "EVT_PO_KREDIT", "PEMBELIAN", p02,
              "P-02 Pembelian kredit SKU-03..05 dari V-02",
              {{"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 20000000, 0, "Selective Costing"},
               {"2.1.1.01", "Utang Dagang", 0, 20000000, "V-02 2/10,n/30"}});

        // 10. 08 Sep P-03 V-04 30jt (2/10,n/30)
        int64_t p03 = addPembelian("PO-P03", "FB-P03", "LPB-P03", 4, "2026-09-08", "2026-10-08",
                                   "2/10,n/30", "KREDIT", "DITERIMA", 30000000, 0, 0, 0, 30000000, 30000000,
                                   "P-03 Sepatu Sekolah Hitam Tali & Perekat (SKU-06,07)", "1.1.3.02", 6);
        postJ("2026-09-08", "JB-P03", "EVT_PO_KREDIT", "PEMBELIAN", p03,
              "P-03 Pembelian kredit SKU-06 & SKU-07 dari V-04",
              {{"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 30000000, 0, "FIFO"},
               {"2.1.1.01", "Utang Dagang", 0, 30000000, "V-04 2/10,n/30"}});

        // 11. 08 Sep P-04 V-05 (5jt) & V-06 (15jt) = 20jt
        int64_t p04a = addPembelian("PO-P04A", "FB-P04A", "LPB-P04A", 5, "2026-09-08", "2026-10-08",
                                    "2/10,n/30", "KREDIT", "DITERIMA", 5000000, 0, 0, 0, 5000000, 5000000,
                                    "P-04 Sepatu Olahraga & Sandal bagian V-05", "1.1.3.02", 8);
        int64_t p04b = addPembelian("PO-P04B", "FB-P04B", "LPB-P04B", 6, "2026-09-08", "2026-10-08",
                                    "2/10,n/30", "KREDIT", "DITERIMA", 15000000, 0, 0, 0, 15000000, 15000000,
                                    "P-04 Sepatu Olahraga & Sandal bagian V-06", "1.1.3.02", 10);
        postJ("2026-09-08", "JB-P04", "EVT_PO_KREDIT", "PEMBELIAN", p04a,
              "P-04 Pembelian kredit SKU-08..12 dari V-05 (5jt) & V-06 (15jt)",
              {{"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 20000000, 0, "FIFO"},
               {"2.1.1.01", "Utang Dagang", 0, 20000000, "V-05 & V-06 2/10,n/30"}});

        // 12. 08 Sep P-05 V-07 (20jt 2/10,n/30) & V-08 (20jt n/15 JT 23 Sep)
        int64_t p05a = addPembelian("PO-P05A", "FB-P05A", "LPB-P05A", 7, "2026-09-08", "2026-10-08",
                                    "2/10,n/30", "KREDIT", "DITERIMA", 20000000, 0, 0, 0, 20000000, 20000000,
                                    "P-05 Tas Ransel & Peralatan Sekolah V-07", "1.1.3.03", 13);
        int64_t p05b = addPembelian("PO-P05B", "FB-P05B", "LPB-P05B", 8, "2026-09-08", "2026-09-23",
                                    "n/15", "KREDIT", "DITERIMA", 20000000, 0, 0, 0, 20000000, 20000000,
                                    "P-05 Buku & Alat Tulis V-08 (n/15)", "1.1.3.03", 15);
        postJ("2026-09-08", "JB-P05", "EVT_PO_KREDIT", "PEMBELIAN", p05a,
              "P-05 Pembelian kredit SKU-13..20 dari V-07 (20jt) & V-08 (20jt n/15)",
              {{"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 40000000, 0, "Moving Average"},
               {"2.1.1.01", "Utang Dagang", 0, 40000000, "V-07 & V-08"}});

        // 13. 10 Sep P-06 Retur beli V-02 3,2jt (MD-001)
        trans->execSqlSync(
            "INSERT INTO tb_retur (no_bukti, jenis_retur, ref_trx_id, tanggal, partner_id, sku_id, qty, nilai_retur, nilai_hpp, alasan, created_by) "
            "VALUES ('MD-001', 'BELI', ?, '2026-09-10', 2, 3, 10, 3200000, 3200000, 'P-06 Cacat jahitan sol SKU-03 saat inspeksi LPB', ?)",
            p02, executedBy
        );
        postJ("2026-09-10", "MD-001", "EVT_RETUR_BELI", "RETUR", p02,
              "P-06 Retur pembelian SKU-03 ke CV. Alas Kaki Prima (V-02)",
              {{"2.1.1.01", "Utang Dagang", 3200000, 0, "Pengurang utang V-02"},
               {"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 0, 3200000, "Retur SKU-03"}});

        // 14. 11 Sep J-01 Tunai C-20 7,5jt, HPP 5jt
        int64_t j01 = addPenjualan("SO-J01", "FJ-J01", "SJ-J01", 20, "2026-09-11", "2026-09-11",
                                   "Tunai", "TUNAI", "LUNAS", 7500000, 0, 0, 0, 7500000, 0,
                                   "J-01 Penjualan tunai 20 psg SKU-01", "1.1.3.01", 5000000);
        postJ("2026-09-11", "BKM-J01", "EVT_SO_TUNAI", "PENJUALAN", j01,
              "J-01 Penjualan tunai ritel SKU-01 (20 pasang)",
              {{"1.1.1.01", "Kas dan Bank", 7500000, 0, "Kas masuk ritel"},
               {"4.1.1.01", "Penjualan", 0, 7500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 5000000, 0, "HPP Selective Costing"},
               {"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 0, 5000000, "Keluar stok SKU-01"}});

        // 15. 12 Sep J-02 Tunai C-20 15,5jt, HPP 9,5jt
        int64_t j02 = addPenjualan("SO-J02", "FJ-J02", "SJ-J02", 20, "2026-09-12", "2026-09-12",
                                   "Tunai", "TUNAI", "LUNAS", 15500000, 0, 0, 0, 15500000, 0,
                                   "J-02 Penjualan tunai SKU-03 (25) & SKU-04 (10)", "1.1.3.01", 9500000);
        postJ("2026-09-12", "BKM-J02", "EVT_SO_TUNAI", "PENJUALAN", j02,
              "J-02 Penjualan tunai ritel SKU-03 & SKU-04",
              {{"1.1.1.01", "Kas dan Bank", 15500000, 0, "Kas masuk ritel"},
               {"4.1.1.01", "Penjualan", 0, 15500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 9500000, 0, "HPP Selective Costing"},
               {"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 0, 9500000, "Keluar stok SKU-03,04"}});

        // 16. 12 Sep J-03 Tunai C-20 19jt, HPP 12jt (1.1.3.02)
        int64_t j03 = addPenjualan("SO-J03", "FJ-J03", "SJ-J03", 20, "2026-09-12", "2026-09-12",
                                   "Tunai", "TUNAI", "LUNAS", 19000000, 0, 0, 0, 19000000, 0,
                                   "J-03 Penjualan tunai SKU-06..11 (FIFO)", "1.1.3.02", 12000000);
        postJ("2026-09-12", "BKM-J03", "EVT_SO_TUNAI", "PENJUALAN", j03,
              "J-03 Penjualan tunai ritel Sepatu Sekolah & Sandal",
              {{"1.1.1.01", "Kas dan Bank", 19000000, 0, "Kas masuk ritel"},
               {"4.1.1.01", "Penjualan", 0, 19000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 12000000, 0, "HPP FIFO"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 12000000, "Keluar stok FIFO"}});

        // 17. 13 Sep J-04 Kredit C-01 22jt, HPP 14jt (1.1.3.02)
        int64_t j04 = addPenjualan("SO-J04", "FJ-J04", "SJ-J04", 1, "2026-09-13", "2026-10-13",
                                   "2/10,n/30", "KREDIT", "TERKIRIM", 22000000, 0, 0, 0, 22000000, 22000000,
                                   "J-04 Penjualan kredit SD Negeri 01 Surakarta (C-01)", "1.1.3.02", 14000000);
        postJ("2026-09-13", "FJ-J04", "EVT_SO_KREDIT", "PENJUALAN", j04,
              "J-04 Penjualan kredit 2/10,n/30 ke C-01",
              {{"1.1.2.01", "Piutang Dagang", 22000000, 0, "Tagihan C-01"},
               {"4.1.1.01", "Penjualan", 0, 22000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 14000000, 0, "HPP FIFO"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 14000000, "Keluar stok FIFO"}});

        // 18. 14 Sep J-05 Kredit C-02 23jt, HPP 14,5jt (9jt 1.1.3.02 + 5,5jt 1.1.3.03)
        int64_t j05 = addPenjualan("SO-J05", "FJ-J05", "SJ-J05", 2, "2026-09-14", "2026-10-14",
                                   "2/10,n/30", "KREDIT", "TERKIRIM", 23000000, 0, 0, 0, 23000000, 23000000,
                                   "J-05 Penjualan kredit SMP Negeri 04 Surakarta (C-02)", "1.1.3.02", 14500000);
        postJ("2026-09-14", "FJ-J05", "EVT_SO_KREDIT", "PENJUALAN", j05,
              "J-05 Penjualan kredit 2/10,n/30 ke C-02 (Sepatu & Tas)",
              {{"1.1.2.01", "Piutang Dagang", 23000000, 0, "Tagihan C-02"},
               {"4.1.1.01", "Penjualan", 0, 23000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 14500000, 0, "HPP gabungan"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 9000000, "Alokasi HPP Sepatu"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 5500000, "Alokasi HPP Tas"}});

        // 19. 14 Sep J-06 Kredit C-04 (20jt, HPP 12,5jt) & C-17 (1,5jt, HPP 1jt) -> total HPP 13,5jt (1.1.3.03)
        int64_t j06a = addPenjualan("SO-J06A", "FJ-J06A", "SJ-J06A", 4, "2026-09-14", "2026-10-14",
                                    "2/10,n/30", "KREDIT", "TERKIRIM", 20000000, 0, 0, 0, 20000000, 20000000,
                                    "J-06 Penjualan kredit Toko Sepatu Ceria Boyolali (C-04)", "1.1.3.03", 12500000);
        int64_t j06b = addPenjualan("SO-J06B", "FJ-J06B", "SJ-J06B", 17, "2026-09-14", "2026-10-14",
                                    "n/30", "KREDIT", "TERKIRIM", 1500000, 0, 0, 0, 1500000, 1500000,
                                    "J-06 Penjualan kredit Toko Sandang Pangan Wonogiri (C-17)", "1.1.3.03", 1000000);
        postJ("2026-09-14", "FJ-J06A", "EVT_SO_KREDIT", "PENJUALAN", j06a,
              "J-06a Penjualan kredit ke C-04 (2/10,n/30)",
              {{"1.1.2.01", "Piutang Dagang", 20000000, 0, "Tagihan C-04"},
               {"4.1.1.01", "Penjualan", 0, 20000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 12500000, 0, "HPP Moving Average"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 12500000, "Keluar stok MovAvg"}});
        postJ("2026-09-14", "FJ-J06B", "EVT_SO_KREDIT", "PENJUALAN", j06b,
              "J-06b Penjualan kredit ke C-17 (n/30 JT 14 Okt)",
              {{"1.1.2.01", "Piutang Dagang", 1500000, 0, "Tagihan C-17"},
               {"4.1.1.01", "Penjualan", 0, 1500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 1000000, 0, "HPP Moving Average"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 1000000, "Keluar stok MovAvg"}});

        // 20. 15 Sep P-07 Lunas P-01 V-01 25jt, diskon 500rb (1.1.3.01), kas 24,5jt
        trans->execSqlSync(
            "UPDATE tb_pembelian SET status_dok='DIBAYAR', diskon_didapat=500000, sisa_utang=0 WHERE trx_id=?",
            p01
        );
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKK-P07', 'UTANG', ?, '2026-09-15', 25000000, 500000, 0, 24500000, 'P-07 Pelunasan P-01 V-01 dalam masa diskon 2%', ?)",
            p01, executedBy
        );
        postJ("2026-09-15", "BKK-P07", "EVT_BKK_UTANG_DISKON", "PELUNASAN_UTANG", p01,
              "P-07 Pelunasan utang V-01 dengan diskon 2%",
              {{"2.1.1.01", "Utang Dagang", 25000000, 0, "Lunas P-01"},
               {"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 0, 500000, "Diskon 2% kurangi persediaan"},
               {"1.1.1.01", "Kas dan Bank", 0, 24500000, "Kas keluar BKK-P07"}});

        // 21. 15 Sep P-08 Lunas P-03 V-04 30jt, diskon 600rb (1.1.3.02), kas 29,4jt
        trans->execSqlSync(
            "UPDATE tb_pembelian SET status_dok='DIBAYAR', diskon_didapat=600000, sisa_utang=0 WHERE trx_id=?",
            p03
        );
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKK-P08', 'UTANG', ?, '2026-09-15', 30000000, 600000, 0, 29400000, 'P-08 Pelunasan P-03 V-04 dalam masa diskon 2%', ?)",
            p03, executedBy
        );
        postJ("2026-09-15", "BKK-P08", "EVT_BKK_UTANG_DISKON", "PELUNASAN_UTANG", p03,
              "P-08 Pelunasan utang V-04 dengan diskon 2%",
              {{"2.1.1.01", "Utang Dagang", 30000000, 0, "Lunas P-03"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 600000, "Diskon 2% kurangi persediaan"},
               {"1.1.1.01", "Kas dan Bank", 0, 29400000, "Kas keluar BKK-P08"}});

        // 22. 15 Sep P-09 Lunas P-04 bagian V-05 (5jt, diskon 100rb -> 1.1.3.02) & P-05 bagian V-07 (20jt, diskon 400rb -> 1.1.3.03)
        trans->execSqlSync("UPDATE tb_pembelian SET status_dok='DIBAYAR', diskon_didapat=100000, sisa_utang=0 WHERE trx_id=?", p04a);
        trans->execSqlSync("UPDATE tb_pembelian SET status_dok='DIBAYAR', diskon_didapat=400000, sisa_utang=0 WHERE trx_id=?", p05a);
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) VALUES "
            "('BKK-P09A', 'UTANG', ?, '2026-09-15', 5000000, 100000, 0, 4900000, 'P-09 Pelunasan V-05 diskon 2%', ?),"
            "('BKK-P09B', 'UTANG', ?, '2026-09-15', 20000000, 400000, 0, 19600000, 'P-09 Pelunasan V-07 diskon 2%', ?)",
            p04a, executedBy, p05a, executedBy
        );
        postJ("2026-09-15", "BKK-P09", "EVT_BKK_UTANG_DISKON", "PELUNASAN_UTANG", p04a,
              "P-09 Pelunasan utang V-05 & V-07 dalam masa diskon 2%",
              {{"2.1.1.01", "Utang Dagang", 25000000, 0, "Lunas V-05 (5jt) & V-07 (20jt)"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 100000, "Diskon 2% V-05"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 400000, "Diskon 2% V-07"},
               {"1.1.1.01", "Kas dan Bank", 0, 24500000, "Kas keluar BKK-P09"}});

        // 23. 16 Sep J-07 Retur C-02 20 psg SKU-06: 2,8jt (HPP 1,8jt) - MK-001
        trans->execSqlSync(
            "INSERT INTO tb_retur (no_bukti, jenis_retur, ref_trx_id, tanggal, partner_id, sku_id, qty, nilai_retur, nilai_hpp, alasan, created_by) "
            "VALUES ('MK-001', 'JUAL', ?, '2026-09-16', 2, 6, 20, 2800000, 1800000, 'J-07 Ketidaksesuaian ukuran SKU-06 dari C-02', ?)",
            j05, executedBy
        );
        trans->execSqlSync(
            "UPDATE tb_penjualan SET retur_total=2800000, total_neto=20200000, sisa_piutang=20200000 WHERE trx_id=?",
            j05
        );
        postJ("2026-09-16", "MK-001", "EVT_RETUR_JUAL", "RETUR", j05,
              "J-07 Retur penjualan dari SMP Negeri 04 Surakarta (C-02)",
              {{"4.1.3.01", "Retur Penjualan", 2800000, 0, "Pengurang penjualan bruto"},
               {"1.1.2.01", "Piutang Dagang", 0, 2800000, "Pengurang piutang C-02"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 1800000, 0, "Kembalikan stok SKU-06"},
               {"5.1.1.01", "Harga Pokok Penjualan", 0, 1800000, "Balik HPP"}});

        // 24. 21 Sep J-08 Lunas C-01 hari ke-8: pokok 22jt, diskon 440rb, kas 21.560.000
        trans->execSqlSync(
            "UPDATE tb_penjualan SET status_dok='LUNAS', diskon_diberikan=440000, sisa_piutang=0 WHERE trx_id=?",
            j04
        );
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKM-J08', 'PIUTANG', ?, '2026-09-21', 22000000, 440000, 0, 21560000, 'J-08 Pelunasan C-01 hari ke-8 (diskon 2%)', ?)",
            j04, executedBy
        );
        postJ("2026-09-21", "BKM-J08", "EVT_BKM_DISKON", "PELUNASAN_PIUTANG", j04,
              "J-08 Penerimaan pelunasan piutang C-01 hari ke-8 (diskon 2%)",
              {{"1.1.1.01", "Kas dan Bank", 21560000, 0, "Kas masuk BKM-J08"},
               {"4.1.3.02", "Diskon Penjualan", 440000, 0, "Diskon 2%"},
               {"1.1.2.01", "Piutang Dagang", 0, 22000000, "Lunas faktur FJ-J04"}});

        // 25. 22 Sep J-09 Lunas sisa C-02 hari ke-8: pokok 20,2jt, diskon 404rb, kas 19.796.000
        trans->execSqlSync(
            "UPDATE tb_penjualan SET status_dok='LUNAS', diskon_diberikan=404000, sisa_piutang=0 WHERE trx_id=?",
            j05
        );
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKM-J09', 'PIUTANG', ?, '2026-09-22', 20200000, 404000, 0, 19796000, 'J-09 Pelunasan C-02 hari ke-8 (diskon 2%)', ?)",
            j05, executedBy
        );
        postJ("2026-09-22", "BKM-J09", "EVT_BKM_DISKON", "PELUNASAN_PIUTANG", j05,
              "J-09 Penerimaan pelunasan sisa piutang C-02 hari ke-8 (diskon 2%)",
              {{"1.1.1.01", "Kas dan Bank", 19796000, 0, "Kas masuk BKM-J09"},
               {"4.1.3.02", "Diskon Penjualan", 404000, 0, "Diskon 2%"},
               {"1.1.2.01", "Piutang Dagang", 0, 20200000, "Lunas faktur FJ-J05"}});

        // 26. 25 Sep P-10 Lunas P-05 V-08 20jt terlambat + denda 400rb
        trans->execSqlSync(
            "UPDATE tb_pembelian SET status_dok='DIBAYAR', denda_dibayar=400000, sisa_utang=0 WHERE trx_id=?",
            p05b
        );
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKK-P10', 'UTANG', ?, '2026-09-25', 20000000, 0, 400000, 20400000, 'P-10 Pelunasan V-08 lewat JT + denda kontrak', ?)",
            p05b, executedBy
        );
        postJ("2026-09-25", "BKK-P10", "EVT_BKK_UTANG_DENDA", "PELUNASAN_UTANG", p05b,
              "P-10 Pelunasan utang V-08 melewati JT 23 Sep + denda Rp 400.000",
              {{"2.1.1.01", "Utang Dagang", 20000000, 0, "Lunas utang V-08"},
               {"6.2.2.01", "Beban Denda Keterlambatan", 400000, 0, "Denda kontrak V-08"},
               {"1.1.1.01", "Kas dan Bank", 0, 20400000, "Kas keluar BKK-P10"}});

        // 27. 19 Sep SPB-003 (pemakaian bahan 6,5jt) & 28 Sep U-08 (isi ulang kas kecil 3,5jt)
        trans->execSqlSync(
            "INSERT INTO tb_produksi_reparasi (no_spk, no_spb, tanggal, jenis, nama_pelanggan, deskripsi, nilai_jasa, nilai_bahan, status_spk, created_by) "
            "VALUES ('SPK-BAHAN-01', 'SPB-003', '2026-09-19', 'SPB_BAHAN', 'Internal Bengkel', 'Pemakaian bahan reparasi & bordir (sol, lem, benang)', 0, 6500000, 'SELESAI', ?)",
            executedBy
        );
        postJ("2026-09-19", "SPB-003", "EVT_SPB_BAHAN", "PERSEDIAAN", 1,
              "SPB-003 Pemakaian bahan sol, lem & benang bordir",
              {{"6.1.5.01", "Beban Perlengkapan", 6500000, 0, "Pemakaian bahan reparasi"},
               {"1.1.4.01", "Perlengkapan Toko & Reparasi", 0, 6500000, "Pengurang saldo perlengkapan"}});

        trans->execSqlSync(
            "INSERT INTO tb_kas_kecil (no_bukti, tanggal, jenis, kode_akun_beban, nominal, keterangan, status_isi_ulang, created_by) VALUES "
            "('KK-001', '2026-09-20', 'PENGELUARAN', '6.1.4.01', 2100000, 'Pengeluaran ongkos kirim ritel via Kas Kecil', 'DIISI_ULANG', ?),"
            "('KK-002', '2026-09-24', 'PENGELUARAN', '6.1.5.01', 1400000, 'Pengeluaran perlengkapan toko via Kas Kecil', 'DIISI_ULANG', ?),"
            "('BKK-U08', '2026-09-28', 'PENGISIAN_KEMBALI', NULL, 3500000, 'U-08 Pengisian kembali dana Kas Kecil Imprest', 'DIISI_ULANG', ?)",
            executedBy, executedBy, executedBy
        );
        postJ("2026-09-28", "BKK-U08", "EVT_KK_ISI_ULANG", "KAS_KECIL", 2,
              "U-08 Pertanggungjawaban & pengisian kembali Kas Kecil Imprest",
              {{"6.1.4.01", "Beban Pengiriman", 2100000, 0, "Ongkos kirim dari kas kecil"},
               {"6.1.5.01", "Beban Perlengkapan", 1400000, 0, "Perlengkapan toko dari kas kecil"},
               {"1.1.1.01", "Kas dan Bank", 0, 3500000, "Pengisian kembali kas kecil"}});

        // ====================================================================
        // OKTOBER 2026
        // ====================================================================

        // 28. 01 Okt U-09 Obligasi 100jt (9%/thn)
        int64_t eq2 = addEkuitas("BKM-U09", "2026-10-01", "OBLIGASI_TERBIT", 100000000, "U-09 Penerbitan surat Utang Obligasi kupon 9%/thn");
        postJ("2026-10-01", "BKM-U09", "EVT_OBLIGASI_TERBIT", "EKUITAS", eq2,
              "U-09 Penerbitan Utang Obligasi tunai Rp 100.000.000",
              {{"1.1.1.01", "Kas dan Bank", 100000000, 0, "Dana obligasi masuk"},
               {"2.2.2.01", "Utang Obligasi", 0, 100000000, "Kupon 9%/tahun"}});

        // 29-33. Pembelian Okt P-11 s.d. P-15 (total 68jt, semua masih terbuka per 30 Nov)
        int64_t p11 = addPembelian("PO-P11", "FB-P11", "LPB-P11", 3, "2026-10-03", "2026-11-02",
                                   "n/30", "KREDIT", "DITERIMA", 12000000, 0, 0, 0, 12000000, 12000000,
                                   "P-11 Sepatu Boots & Paskibra (V-03)", "1.1.3.01", 3);
        postJ("2026-10-03", "JB-P11", "EVT_PO_KREDIT", "PEMBELIAN", p11,
              "P-11 Pembelian kredit SKU-03 & SKU-05 dari V-03",
              {{"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 12000000, 0, "Selective Costing"},
               {"2.1.1.01", "Utang Dagang", 0, 12000000, "V-03 n/30"}});

        int64_t p12 = addPembelian("PO-P12", "FB-P12", "LPB-P12", 4, "2026-10-04", "2026-11-03",
                                   "2/10,n/30", "KREDIT", "DITERIMA", 16000000, 0, 0, 0, 16000000, 16000000,
                                   "P-12 Sepatu Sekolah & Olahraga (V-04)", "1.1.3.02", 6);
        postJ("2026-10-04", "JB-P12", "EVT_PO_KREDIT", "PEMBELIAN", p12,
              "P-12 Pembelian kredit SKU-06..09 dari V-04",
              {{"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 16000000, 0, "FIFO"},
               {"2.1.1.01", "Utang Dagang", 0, 16000000, "V-04 2/10,n/30"}});

        int64_t p13a = addPembelian("PO-P13A", "FB-P13A", "LPB-P13A", 5, "2026-10-04", "2026-11-03",
                                    "2/10,n/30", "KREDIT", "DITERIMA", 5000000, 0, 0, 0, 5000000, 5000000,
                                    "P-13 Sandal Jepit & Selop (V-05)", "1.1.3.02", 10);
        int64_t p13b = addPembelian("PO-P13B", "FB-P13B", "LPB-P13B", 6, "2026-10-04", "2026-11-03",
                                    "2/10,n/30", "KREDIT", "DITERIMA", 5000000, 0, 0, 0, 5000000, 5000000,
                                    "P-13 Sandal Gunung (V-06)", "1.1.3.02", 12);
        postJ("2026-10-04", "JB-P13", "EVT_PO_KREDIT", "PEMBELIAN", p13a,
              "P-13 Pembelian kredit SKU-10..12 dari V-05 & V-06",
              {{"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 10000000, 0, "FIFO"},
               {"2.1.1.01", "Utang Dagang", 0, 10000000, "V-05 & V-06"}});

        int64_t p14a = addPembelian("PO-P14A", "FB-P14A", "LPB-P14A", 7, "2026-10-05", "2026-11-04",
                                    "n/30", "KREDIT", "DITERIMA", 9000000, 0, 0, 0, 9000000, 9000000,
                                    "P-14 Tas Ransel SD (V-07)", "1.1.3.03", 13);
        int64_t p14b = addPembelian("PO-P14B", "FB-P14B", "LPB-P14B", 9, "2026-10-05", "2026-11-04",
                                    "n/30", "KREDIT", "DITERIMA", 9000000, 0, 0, 0, 9000000, 9000000,
                                    "P-14 Tas Ransel Laptop (V-09)", "1.1.3.03", 14);
        postJ("2026-10-05", "JB-P14", "EVT_PO_KREDIT", "PEMBELIAN", p14a,
              "P-14 Pembelian kredit SKU-13 & SKU-14 dari V-07 & V-09",
              {{"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 18000000, 0, "Moving Average"},
               {"2.1.1.01", "Utang Dagang", 0, 18000000, "V-07 & V-09 n/30"}});

        int64_t p15a = addPembelian("PO-P15A", "FB-P15A", "LPB-P15A", 10, "2026-10-05", "2026-11-04",
                                    "n/30", "KREDIT", "DITERIMA", 6000000, 0, 0, 0, 6000000, 6000000,
                                    "P-15 Alat Tulis & Aksesoris (V-10)", "1.1.3.03", 16);
        int64_t p15b = addPembelian("PO-P15B", "FB-P15B", "LPB-P15B", 18, "2026-10-05", "2026-11-04",
                                    "n/30", "KREDIT", "DITERIMA", 6000000, 0, 0, 0, 6000000, 6000000,
                                    "P-15 Kertas & Kemasan (V-18)", "1.1.3.03", 15);
        postJ("2026-10-05", "JB-P15", "EVT_PO_KREDIT", "PEMBELIAN", p15a,
              "P-15 Pembelian kredit SKU-15..20 dari V-10 & V-18",
              {{"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 12000000, 0, "Moving Average"},
               {"2.1.1.01", "Utang Dagang", 0, 12000000, "V-10 & V-18 n/30"}});

        // 34. 10 Okt U-10 Overhaul mesin 12jt (kapitalisasi)
        trans->execSqlSync(
            "INSERT INTO tb_aset_tetap (kode_aset, nama_aset, kelompok, kode_akun_aset, kode_akun_akum, tgl_perolehan, "
            "harga_perolehan, nilai_residu, masa_manfaat_tahun, kapasitas_total, metode_penyusutan, akumulasi_tercatat, status_aset, created_by) "
            "VALUES ('AST-07', 'Kapitalisasi Overhaul Mesin Jahit & Bordir', 'PERALATAN', '1.2.1.04', '1.2.1.05', '2026-10-10', 12000000, 0, 0, 10000, 'JAM_PEMAKAIAN', 0, 'AKTIF', ?)",
            executedBy
        );
        int64_t bU10 = addPembelian("PO-U10", "BKK-U10", "LPB-U10", 13, "2026-10-10", "2026-10-10",
                                    "Tunai", "OVERHAUL", "DIBAYAR", 12000000, 0, 0, 0, 12000000, 0,
                                    "U-10 Overhaul mesin jahit & bordir V-13", "1.2.1.04");
        postJ("2026-10-10", "BKK-U10", "EVT_OVERHAUL", "PEMBELIAN", bU10,
              "U-10 Kapitalisasi overhaul mesin jahit sol & bordir (V-13)",
              {{"1.2.1.04", "Peralatan dan Mesin Jahit/Bordir", 12000000, 0, "Overhaul menambah masa manfaat"},
               {"1.1.1.01", "Kas dan Bank", 0, 12000000, "Pembayaran tunai"}});

        // 35. 12 Okt J-10 C-03 22jt, HPP 14jt (1.1.3.01)
        int64_t j10 = addPenjualan("SO-J10", "FJ-J10", "SJ-J10", 3, "2026-10-12", "2026-11-11",
                                   "n/30", "KREDIT", "TERKIRIM", 22000000, 0, 0, 0, 22000000, 22000000,
                                   "J-10 Penjualan kredit C-03 Sepatu Kulit & Paskibra", "1.1.3.01", 14000000);
        postJ("2026-10-12", "FJ-J10", "EVT_SO_KREDIT", "PENJUALAN", j10,
              "J-10 Penjualan kredit n/30 ke SMA Negeri 01 Karanganyar (C-03)",
              {{"1.1.2.01", "Piutang Dagang", 22000000, 0, "Tagihan C-03"},
               {"4.1.1.01", "Penjualan", 0, 22000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 14000000, 0, "HPP Selective Costing"},
               {"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 0, 14000000, "Keluar stok"}});

        // 36. 13 Okt J-11 C-06 16,5jt, HPP 10,5jt (1.1.3.01)
        int64_t j11 = addPenjualan("SO-J11", "FJ-J11", "SJ-J11", 6, "2026-10-13", "2026-11-12",
                                   "n/30", "KREDIT", "TERKIRIM", 16500000, 0, 0, 0, 16500000, 16500000,
                                   "J-11 Penjualan kredit C-06 Sepatu Pantofel & Boots", "1.1.3.01", 10500000);
        postJ("2026-10-13", "FJ-J11", "EVT_SO_KREDIT", "PENJUALAN", j11,
              "J-11 Penjualan kredit n/30 ke Toko Bintang Sukoharjo (C-06)",
              {{"1.1.2.01", "Piutang Dagang", 16500000, 0, "Tagihan C-06"},
               {"4.1.1.01", "Penjualan", 0, 16500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 10500000, 0, "HPP Selective Costing"},
               {"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 0, 10500000, "Keluar stok"}});

        // 37. 14 Okt J-12 C-08 21,5jt, HPP 13,5jt (1.1.3.03) -> TERBUKA (menunggak 17 hr per 30 Nov!)
        int64_t j12 = addPenjualan("SO-J12", "FJ-J12", "SJ-J12", 8, "2026-10-14", "2026-11-13",
                                   "n/30", "KREDIT", "TERKIRIM", 21500000, 0, 0, 0, 21500000, 21500000,
                                   "J-12 Penjualan kredit C-08 Tas & Perlengkapan", "1.1.3.03", 13500000);
        postJ("2026-10-14", "FJ-J12", "EVT_SO_KREDIT", "PENJUALAN", j12,
              "J-12 Penjualan kredit n/30 ke SMK Muhammadiyah 02 Solo (C-08)",
              {{"1.1.2.01", "Piutang Dagang", 21500000, 0, "Tagihan C-08 (JT 13 Nov)"},
               {"4.1.1.01", "Penjualan", 0, 21500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 13500000, 0, "HPP Moving Average"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 13500000, "Keluar stok"}});

        // 38. 14 Okt J-13 C-10 18jt, HPP 11,5jt (1.1.3.03) + ongkir 1,5jt -> TERBUKA (menunggak 17 hr per 30 Nov!)
        int64_t j13 = addPenjualan("SO-J13", "FJ-J13", "SJ-J13", 10, "2026-10-14", "2026-11-13",
                                   "n/30", "KREDIT", "TERKIRIM", 18000000, 0, 0, 0, 18000000, 18000000,
                                   "J-13 Penjualan kredit C-10 + ongkos kirim Rp 1,5jt", "1.1.3.03", 11500000);
        postJ("2026-10-14", "FJ-J13", "EVT_SO_KREDIT", "PENJUALAN", j13,
              "J-13 Penjualan kredit n/30 ke Toko Langkah Maju Klaten (C-10) + Ongkir",
              {{"1.1.2.01", "Piutang Dagang", 18000000, 0, "Tagihan C-10 (JT 13 Nov)"},
               {"4.1.1.01", "Penjualan", 0, 18000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 11500000, 0, "HPP Moving Average"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 11500000, "Keluar stok"},
               {"6.1.4.01", "Beban Pengiriman", 1500000, 0, "Ongkos kirim barang"},
               {"1.1.1.01", "Kas dan Bank", 0, 1500000, "Pembayaran ongkos kirim"}});

        // 39. 18 Okt J-14 Lunas C-04 hari ke-34 (20jt + denda 300rb)
        trans->execSqlSync(
            "UPDATE tb_penjualan SET status_dok='LUNAS', denda_diterima=300000, sisa_piutang=0 WHERE trx_id=?",
            j06a
        );
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKM-J14', 'PIUTANG', ?, '2026-10-18', 20000000, 0, 300000, 20300000, 'J-14 Pelunasan C-04 terlambat hari ke-34 (denda 1,5%)', ?)",
            j06a, executedBy
        );
        postJ("2026-10-18", "BKM-J14", "EVT_BKM_DENDA", "PELUNASAN_PIUTANG", j06a,
              "J-14 Pelunasan piutang C-04 hari ke-34 + denda 1,5%",
              {{"1.1.1.01", "Kas dan Bank", 20300000, 0, "Kas masuk + denda"},
               {"1.1.2.01", "Piutang Dagang", 0, 20000000, "Lunas pokok C-04"},
               {"4.2.1.01", "Pendapatan Denda Keterlambatan", 0, 300000, "Denda 1,5%"}});

        // 40. 22 Okt U-11A Lunas C-03 (22jt) & C-06 (16,5jt)
        trans->execSqlSync("UPDATE tb_penjualan SET status_dok='LUNAS', sisa_piutang=0 WHERE trx_id IN (?, ?)", j10, j11);
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) VALUES "
            "('BKM-U11A-1', 'PIUTANG', ?, '2026-10-22', 22000000, 0, 0, 22000000, 'U-11A Pelunasan normal C-03', ?),"
            "('BKM-U11A-2', 'PIUTANG', ?, '2026-10-22', 16500000, 0, 0, 16500000, 'U-11A Pelunasan normal C-06', ?)",
            j10, executedBy, j11, executedBy
        );
        postJ("2026-10-22", "BKM-U11A", "EVT_BKM_NORMAL", "PELUNASAN_PIUTANG", j10,
              "U-11A Pelunasan piutang normal C-03 (22jt) & C-06 (16,5jt)",
              {{"1.1.1.01", "Kas dan Bank", 38500000, 0, "Kas masuk tanpa diskon"},
               {"1.1.2.01", "Piutang Dagang", 0, 38500000, "Lunas C-03 & C-06"}});

        // 41. 25 Okt U-11B Hapus piutang C-17 1,5jt (BM-004)
        trans->execSqlSync("UPDATE tb_penjualan SET status_dok='LUNAS', sisa_piutang=0 WHERE trx_id=?", j06b);
        postJ("2026-10-25", "BM-004", "EVT_HAPUS_PIUTANG", "PENJUALAN", j06b,
              "U-11B Penghapusan piutang tak tertagih C-17",
              {{"1.1.2.02", "Cadangan Kerugian Piutang", 1500000, 0, "Beban ke cadangan"},
               {"1.1.2.01", "Piutang Dagang", 0, 1500000, "Hapus piutang C-17"}});

        // ====================================================================
        // NOVEMBER 2026
        // ====================================================================

        // 42-46. 02-04 Nov P-16..P-20 Tunai seketika (tanpa diskon sesuai Bab 10.8)
        int64_t p16 = addPembelian("PO-P16", "FB-P16", "LPB-P16", 1, "2026-11-02", "2026-11-02",
                                   "2/10,n/30", "TUNAI", "DIBAYAR", 20000000, 0, 0, 0, 20000000, 0,
                                   "P-16 Sepatu Pantofel & Loafer tunai seketika (tanpa diskon)", "1.1.3.01", 1);
        postJ("2026-11-02", "JB-P16", "EVT_PO_TUNAI", "PEMBELIAN", p16,
              "P-16 Pembelian tunai seketika SKU-01,02,04 (tanpa diskon 2/10)",
              {{"1.1.3.01", "Persediaan Sepatu Kulit & Khusus", 20000000, 0, "V-01 & V-02"},
               {"1.1.1.01", "Kas dan Bank", 0, 20000000, "Tunai seketika"}});

        int64_t p17 = addPembelian("PO-P17", "FB-P17", "LPB-P17", 4, "2026-11-03", "2026-11-03",
                                   "2/10,n/30", "TUNAI", "DIBAYAR", 12000000, 0, 0, 0, 12000000, 0,
                                   "P-17 Sepatu Sekolah & Olahraga tunai seketika", "1.1.3.02", 6);
        postJ("2026-11-03", "JB-P17", "EVT_PO_TUNAI", "PEMBELIAN", p17,
              "P-17 Pembelian tunai seketika SKU-06..09 dari V-04",
              {{"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 12000000, 0, "V-04"},
               {"1.1.1.01", "Kas dan Bank", 0, 12000000, "Tunai seketika"}});

        int64_t p18 = addPembelian("PO-P18", "FB-P18", "LPB-P18", 6, "2026-11-03", "2026-11-03",
                                   "2/10,n/30", "TUNAI", "DIBAYAR", 8000000, 0, 0, 0, 8000000, 0,
                                   "P-18 Sandal Harian & Gunung tunai seketika", "1.1.3.02", 10);
        postJ("2026-11-03", "JB-P18", "EVT_PO_TUNAI", "PEMBELIAN", p18,
              "P-18 Pembelian tunai seketika SKU-10..12 dari V-06",
              {{"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 8000000, 0, "V-06"},
               {"1.1.1.01", "Kas dan Bank", 0, 8000000, "Tunai seketika"}});

        int64_t p19 = addPembelian("PO-P19", "FB-P19", "LPB-P19", 9, "2026-11-04", "2026-11-04",
                                   "n/30", "TUNAI", "DIBAYAR", 9000000, 0, 0, 0, 9000000, 0,
                                   "P-19 Tas Ransel & Laptop tunai seketika", "1.1.3.03", 13);
        postJ("2026-11-04", "JB-P19", "EVT_PO_TUNAI", "PEMBELIAN", p19,
              "P-19 Pembelian tunai seketika SKU-13,14 dari V-09",
              {{"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 9000000, 0, "V-09"},
               {"1.1.1.01", "Kas dan Bank", 0, 9000000, "Tunai seketika"}});

        int64_t p20 = addPembelian("PO-P20", "FB-P20", "LPB-P20", 10, "2026-11-04", "2026-11-04",
                                   "n/30", "TUNAI", "DIBAYAR", 6000000, 0, 0, 0, 6000000, 0,
                                   "P-20 Perlengkapan Sekolah & Kemasan tunai seketika", "1.1.3.03", 15);
        postJ("2026-11-04", "JB-P20", "EVT_PO_TUNAI", "PEMBELIAN", p20,
              "P-20 Pembelian tunai seketika SKU-15..20 dari V-10,19,20",
              {{"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 6000000, 0, "V-10,19,20"},
               {"1.1.1.01", "Kas dan Bank", 0, 6000000, "Tunai seketika"}});

        // 47. 06 Nov J-15 Tunai C-20 12jt, HPP 7,5jt (1.1.3.02)
        int64_t j15 = addPenjualan("SO-J15", "FJ-J15", "SJ-J15", 20, "2026-11-06", "2026-11-06",
                                   "Tunai", "TUNAI", "LUNAS", 12000000, 0, 0, 0, 12000000, 0,
                                   "J-15 Penjualan tunai Sepatu Sekolah & Sandal", "1.1.3.02", 7500000);
        postJ("2026-11-06", "BKM-J15", "EVT_SO_TUNAI", "PENJUALAN", j15,
              "J-15 Penjualan tunai ritel Sepatu Sekolah & Sandal",
              {{"1.1.1.01", "Kas dan Bank", 12000000, 0, "Kas masuk ritel"},
               {"4.1.1.01", "Penjualan", 0, 12000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 7500000, 0, "HPP FIFO"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 7500000, "Keluar stok"}});

        // 48. 07 Nov J-16 Tunai C-20 11,5jt, HPP 7,2jt (1.1.3.03)
        int64_t j16 = addPenjualan("SO-J16", "FJ-J16", "SJ-J16", 20, "2026-11-07", "2026-11-07",
                                   "Tunai", "TUNAI", "LUNAS", 11500000, 0, 0, 0, 11500000, 0,
                                   "J-16 Penjualan tunai Tas Ransel & Alat Tulis", "1.1.3.03", 7200000);
        postJ("2026-11-07", "BKM-J16", "EVT_SO_TUNAI", "PENJUALAN", j16,
              "J-16 Penjualan tunai ritel Tas Ransel & Alat Tulis",
              {{"1.1.1.01", "Kas dan Bank", 11500000, 0, "Kas masuk ritel"},
               {"4.1.1.01", "Penjualan", 0, 11500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 7200000, 0, "HPP Moving Average"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 7200000, "Keluar stok"}});

        // 49. 08 Nov J-17 Tunai C-20 11,5jt, HPP 7,3jt (1.1.3.03)
        int64_t j17 = addPenjualan("SO-J17", "FJ-J17", "SJ-J17", 20, "2026-11-08", "2026-11-08",
                                   "Tunai", "TUNAI", "LUNAS", 11500000, 0, 0, 0, 11500000, 0,
                                   "J-17 Penjualan tunai Seragam, Kaos Kaki & Bekal", "1.1.3.03", 7300000);
        postJ("2026-11-08", "BKM-J17", "EVT_SO_TUNAI", "PENJUALAN", j17,
              "J-17 Penjualan tunai ritel Paket Seragam, Kaos Kaki & Bekal",
              {{"1.1.1.01", "Kas dan Bank", 11500000, 0, "Kas masuk ritel"},
               {"4.1.1.01", "Penjualan", 0, 11500000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 7300000, 0, "HPP Moving Average"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 7300000, "Keluar stok"}});

        // 50. 09 Nov J-18 Kredit C-07 & C-09 18jt, HPP 11,5jt (1.1.3.02)
        int64_t j18a = addPenjualan("SO-J18A", "FJ-J18A", "SJ-J18A", 7, "2026-11-09", "2026-12-09",
                                    "2/10,n/30", "KREDIT", "TERKIRIM", 9000000, 0, 0, 0, 9000000, 9000000,
                                    "J-18 Penjualan kredit Yayasan Pelita Harapan (C-07)", "1.1.3.02", 5750000);
        addPenjualan("SO-J18B", "FJ-J18B", "SJ-J18B", 9, "2026-11-09", "2026-12-09",
                     "2/10,n/30", "KREDIT", "TERKIRIM", 9000000, 0, 0, 0, 9000000, 9000000,
                     "J-18 Penjualan kredit CV Mitra Seragam (C-09)", "1.1.3.02", 5750000);
        postJ("2026-11-09", "FJ-J18", "EVT_SO_KREDIT", "PENJUALAN", j18a,
              "J-18 Penjualan kredit 2/10,n/30 ke C-07 & C-09",
              {{"1.1.2.01", "Piutang Dagang", 18000000, 0, "Tagihan C-07 & C-09 (JT 09 Des)"},
               {"4.1.1.01", "Penjualan", 0, 18000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 11500000, 0, "HPP FIFO"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 11500000, "Keluar stok"}});

        // 51. 10 Nov J-19 Kredit C-11, C-12, C-13 15jt, HPP 9,5jt (1.1.3.02)
        int64_t j19a = addPenjualan("SO-J19A", "FJ-J19A", "SJ-J19A", 11, "2026-11-10", "2026-12-10",
                                    "2/10,n/30", "KREDIT", "TERKIRIM", 5000000, 0, 0, 0, 5000000, 5000000,
                                    "J-19 Penjualan kredit SDIT Nur Hidayah (C-11)", "1.1.3.02", 3200000);
        addPenjualan("SO-J19B", "FJ-J19B", "SJ-J19B", 12, "2026-11-10", "2026-12-10",
                     "2/10,n/30", "KREDIT", "TERKIRIM", 5000000, 0, 0, 0, 5000000, 5000000,
                     "J-19 Penjualan kredit Toko Laris (C-12)", "1.1.3.02", 3200000);
        addPenjualan("SO-J19C", "FJ-J19C", "SJ-J19C", 13, "2026-11-10", "2026-12-10",
                     "n/30", "KREDIT", "TERKIRIM", 5000000, 0, 0, 0, 5000000, 5000000,
                     "J-19 Penjualan kredit Ponpes Assalam (C-13)", "1.1.3.02", 3100000);
        postJ("2026-11-10", "FJ-J19", "EVT_SO_KREDIT", "PENJUALAN", j19a,
              "J-19 Penjualan kredit ke C-11, C-12 & C-13",
              {{"1.1.2.01", "Piutang Dagang", 15000000, 0, "Tagihan C-11, C-12, C-13 (JT 10 Des)"},
               {"4.1.1.01", "Penjualan", 0, 15000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 9500000, 0, "HPP FIFO"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 9500000, "Keluar stok"}});

        // 52. 10 Nov J-20 Kredit C-14,15,16,18,19 14jt (HPP 9jt: 1,5jt 1.1.3.02 + 7,5jt 1.1.3.03) + Jasa SPK-01..15 25jt
        int64_t j20a = addPenjualan("SO-J20A", "FJ-J20A", "SJ-J20A", 14, "2026-11-10", "2026-12-10",
                                    "2/10,n/30", "KREDIT", "TERKIRIM", 3000000, 0, 0, 0, 3000000, 3000000,
                                    "J-20 Penjualan kredit Toko Gaya Baru Sragen (C-14)", "1.1.3.02", 1500000);
        addPenjualan("SO-J20B", "FJ-J20B", "SJ-J20B", 15, "2026-11-10", "2026-12-10",
                     "n/30", "KREDIT", "TERKIRIM", 3000000, 0, 0, 0, 3000000, 3000000,
                     "J-20 Penjualan kredit Dinas Pendidikan (C-15)", "1.1.3.03", 2000000);
        addPenjualan("SO-J20C", "FJ-J20C", "SJ-J20C", 16, "2026-11-10", "2026-12-10",
                     "2/10,n/30", "KREDIT", "TERKIRIM", 3000000, 0, 0, 0, 3000000, 3000000,
                     "J-20 Penjualan kredit Koperasi Pemkot (C-16)", "1.1.3.03", 2000000);
        addPenjualan("SO-J20D", "FJ-J20D", "SJ-J20D", 18, "2026-11-10", "2026-12-10",
                     "2/10,n/30", "KREDIT", "TERKIRIM", 2500000, 0, 0, 0, 2500000, 2500000,
                     "J-20 Penjualan kredit SMA Kristen 01 (C-18)", "1.1.3.03", 1750000);
        addPenjualan("SO-J20E", "FJ-J20E", "SJ-J20E", 19, "2026-11-10", "2026-12-10",
                     "2/10,n/30", "KREDIT", "TERKIRIM", 2500000, 0, 0, 0, 2500000, 2500000,
                     "J-20 Penjualan kredit Grosir Klewer (C-19)", "1.1.3.03", 1750000);
        postJ("2026-11-10", "FJ-J20", "EVT_SO_KREDIT", "PENJUALAN", j20a,
              "J-20 Penjualan kredit ke C-14, C-15, C-16, C-18 & C-19",
              {{"1.1.2.01", "Piutang Dagang", 14000000, 0, "Tagihan C-14..C-19 (JT 10 Des)"},
               {"4.1.1.01", "Penjualan", 0, 14000000, "Pendapatan penjualan"},
               {"5.1.1.01", "Harga Pokok Penjualan", 9000000, 0, "Alokasi HPP J-20"},
               {"1.1.3.02", "Persediaan Sepatu Sekolah & Sandal", 0, 1500000, "Alokasi 1.1.3.02"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 7500000, "Alokasi 1.1.3.03"}});

        // SPK-01..15 Jasa Reparasi & Bordir 25jt
        for (int i = 1; i <= 15; ++i) {
            char spkCode[16];
            std::snprintf(spkCode, sizeof(spkCode), "SPK-%02d", i);
            int64_t val = (i <= 5) ? 2000000 : 1500000; // 5*2M + 10*1.5M = 25M
            trans->execSqlSync(
                "INSERT INTO tb_produksi_reparasi (no_spk, no_spb, tanggal, jenis, nama_pelanggan, deskripsi, nilai_jasa, nilai_bahan, status_spk, created_by) "
                "VALUES (?, NULL, '2026-11-10', 'SPK_JASA', 'Pelanggan Jasa Sekolah/Ritel', 'Jasa bordir seragam & reparasi sepatu', ?, 0, 'SELESAI', ?)",
                std::string(spkCode), val, executedBy
            );
        }
        postJ("2026-11-10", "BKM-012", "EVT_JASA_REPARASI", "PRODUKSI", 1,
              "J-20 Penyelesaian 15 SPK jasa bordir seragam & reparasi sepatu (SPK-01..15)",
              {{"1.1.1.01", "Kas dan Bank", 25000000, 0, "Penerimaan tunai jasa SPK-01..15"},
               {"4.1.2.01", "Pendapatan Jasa Reparasi & Bordir", 0, 25000000, "Pendapatan jasa selesai"}});

        // 53. 12 Nov U-12 Pulih & terima kas C-17 1,5jt
        trans->execSqlSync(
            "INSERT INTO tb_pelunasan (no_bukti, jenis, ref_trx_id, tanggal, pokok_bayar, diskon, denda, kas_total, keterangan, created_by) "
            "VALUES ('BKM-U12', 'PIUTANG', ?, '2026-11-12', 1500000, 0, 0, 1500000, 'U-12 Pemulihan & pelunasan piutang C-17', ?)",
            j06b, executedBy
        );
        postJ("2026-11-12", "BKM-U12", "EVT_PULIH_PIUTANG", "PELUNASAN_PIUTANG", j06b,
              "U-12 Pemulihan piutang C-17 yang telah dihapuskan & penerimaan kas",
              {{"1.1.2.01", "Piutang Dagang", 1500000, 0, "Pemulihan piutang C-17"},
               {"1.1.2.02", "Cadangan Kerugian Piutang", 0, 1500000, "Balik cadangan C-17"},
               {"1.1.1.01", "Kas dan Bank", 1500000, 0, "Kas masuk pelunasan C-17"},
               {"1.1.2.01", "Piutang Dagang", 0, 1500000, "Lunas C-17"}});

        // 54. 15 Nov U-13 Saham tambahan 50jt & Dividen 15jt
        int64_t eq3 = addEkuitas("BKM-U13", "2026-11-15", "SAHAM_TAMBAHAN", 50000000, "U-13 Penerbitan saham baru investor");
        postJ("2026-11-15", "BKM-U13", "EVT_MODAL_SAHAM", "EKUITAS", eq3,
              "U-13 Penerbitan saham tambahan investor baru",
              {{"1.1.1.01", "Kas dan Bank", 50000000, 0, "Setoran saham baru"},
               {"3.1.1.01", "Modal Saham", 0, 50000000, "Modal saham tambahan"}});

        int64_t eq4 = addEkuitas("BKK-U13", "2026-11-15", "DIVIDEN", 15000000, "U-13 Pembagian dividen tunai");
        postJ("2026-11-15", "BKK-U13", "EVT_DIVIDEN", "EKUITAS", eq4,
              "U-13 Pembagian dividen tunai kepada pemegang saham",
              {{"3.1.3.01", "Dividen", 15000000, 0, "Pembagian dividen"},
               {"1.1.1.01", "Kas dan Bank", 0, 15000000, "Kas keluar dividen"}});

        // 55. 28 Nov U-14 Gaji tunai 28jt + akrual 10jt (sesuai kronologi Bab 10.4)
        auto g1 = trans->execSqlSync(
            "INSERT INTO tb_penggajian (no_bukti, periode_id, tanggal, jenis_proses, total_upah_perajin, total_gaji_staf, total_beban, keterangan, created_by) "
            "VALUES ('BKK-U14', 1, '2026-11-28', 'TUNAI', 10000000, 18000000, 28000000, 'U-14 Pembayaran gaji & upah berjalan', ?)",
            executedBy
        );
        postJ("2026-11-28", "BKK-U14", "EVT_PAYROLL_TUNAI", "PENGGAJIAN", static_cast<int64_t>(g1.insertId()),
              "U-14 Pembayaran beban gaji & upah (perajin Rp 10jt + staf Rp 18jt)",
              {{"6.1.1.01", "Beban Gaji dan Upah", 28000000, 0, "Upah perajin 10jt & gaji staf 18jt"},
               {"1.1.1.01", "Kas dan Bank", 0, 28000000, "Pembayaran tunai gaji"}});

        auto g2 = trans->execSqlSync(
            "INSERT INTO tb_penggajian (no_bukti, periode_id, tanggal, jenis_proses, total_upah_perajin, total_gaji_staf, total_beban, keterangan, created_by) "
            "VALUES ('BM-U14', 1, '2026-11-28', 'AKRUAL', 4000000, 6000000, 10000000, 'U-14 Akrual utang gaji & upah akhir bulan', ?)",
            executedBy
        );
        int64_t gajiAkrualId = static_cast<int64_t>(g2.insertId());
        trans->execSqlSync(
            "INSERT INTO tb_utang_gaji (gaji_id, tanggal, nominal_awal, sisa_utang, status_lunas, created_by) "
            "VALUES (?, '2026-11-28', 10000000, 0, 'LUNAS', ?)",
            gajiAkrualId, executedBy
        );
        postJ("2026-11-28", "BM-U14", "EVT_PAYROLL_AKRUAL", "PENGGAJIAN", gajiAkrualId,
              "U-14 Akrual Utang Gaji & Upah (perajin Rp 4jt + staf Rp 6jt)",
              {{"6.1.1.01", "Beban Gaji dan Upah", 10000000, 0, "Akrual upah 4jt & gaji 6jt"},
               {"2.1.2.01", "Utang Gaji dan Upah", 0, 10000000, "Utang gaji akhir bulan"}});

        // 56. 30 Nov U-15 Pelunasan utang gaji 10jt, pelunasan obligasi 20jt, dan seluruh AJP + U-16
        auto g3 = trans->execSqlSync(
            "INSERT INTO tb_penggajian (no_bukti, periode_id, tanggal, jenis_proses, total_upah_perajin, total_gaji_staf, total_beban, keterangan, created_by) "
            "VALUES ('BKK-U15', 1, '2026-11-30', 'PELUNASAN', 4000000, 6000000, 10000000, 'U-15 Pelunasan Utang Gaji & Upah', ?)",
            executedBy
        );
        postJ("2026-11-30", "BKK-U15A", "EVT_PAYROLL_LUNAS", "PENGGAJIAN", static_cast<int64_t>(g3.insertId()),
              "U-15 Pelunasan Utang Gaji dan Upah",
              {{"2.1.2.01", "Utang Gaji dan Upah", 10000000, 0, "Pelunasan utang gaji"},
               {"1.1.1.01", "Kas dan Bank", 0, 10000000, "Kas keluar"}});

        int64_t eq5 = addEkuitas("BKK-U15B", "2026-11-30", "OBLIGASI_LUNAS", 20000000, "U-15 Pelunasan sebagian pokok Utang Obligasi");
        postJ("2026-11-30", "BKK-U15B", "EVT_OBLIGASI_LUNAS", "EKUITAS", eq5,
              "U-15 Pelunasan sebagian pokok Utang Obligasi Rp 20.000.000",
              {{"2.2.2.01", "Utang Obligasi", 20000000, 0, "Pengurang pokok obligasi"},
               {"1.1.1.01", "Kas dan Bank", 0, 20000000, "Kas keluar"}});

        // AJP-001: Depresiasi 3 Metode (18jt)
        int64_t ajp1 = postJ("2026-11-30", "AJP-001", "EVT_AJP_DEPRESIASI", "AJP", 1,
              "AJP-001 Depresiasi Gedung (GL), Mesin (Jam 600j) & Kendaraan (DDB)",
              {{"6.1.7.01", "Beban Depresiasi Aset Tetap", 18000000, 0, "Total depresiasi 3 bulan"},
               {"1.2.1.03", "Akumulasi Depresiasi Gedung dan Bangunan", 0, 3000000, "Garis Lurus 20 thn"},
               {"1.2.1.05", "Akumulasi Depresiasi Peralatan & Mesin", 0, 3000000, "Jam Pemakaian 600/10.000 jam"},
               {"1.2.1.07", "Akumulasi Depresiasi Kendaraan", 0, 12000000, "Saldo Menurun Ganda 40%/thn"}});
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, parameter_json, keterangan, is_asumsi, created_by) "
            "VALUES ('AJP-001', 1, '2026-11-30', 'DEPRESIASI', ?, '{\"jam_mesin\":600,\"dasar_mesin\":60000000}', 'Depresiasi 3 metode akhir periode', 0, ?)",
            ajp1, executedBy
        );

        // AJP-002: Deplesi SDA 2jt & Amortisasi Merek 1,5jt
        int64_t ajp2 = postJ("2026-11-30", "AJP-002", "EVT_AJP_DEPLESI_AMORT", "AJP", 2,
              "AJP-002 Deplesi SDA (1.000 kg) & Amortisasi Hak Merek (3 bln)",
              {{"6.1.7.02", "Beban Deplesi Sumber Daya Alam", 2000000, 0, "1.000/20.000 kg x 40jt"},
               {"6.1.7.03", "Beban Amortisasi Hak Merek Dagang & Lisensi", 1500000, 0, "3/60 bln x 30jt"},
               {"1.2.2.02", "Akumulasi Deplesi Sumber Daya Alam", 0, 2000000, "Akumulasi deplesi"},
               {"1.2.3.02", "Akumulasi Amortisasi Hak Merek Dagang & Lisensi", 0, 1500000, "Akumulasi amortisasi"}});
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, parameter_json, keterangan, is_asumsi, created_by) "
            "VALUES ('AJP-002', 1, '2026-11-30', 'DEPLESI_AMORT', ?, '{\"sda_kg\":1000}', 'Deplesi SDA & Amortisasi Merek', 0, ?)",
            ajp2, executedBy
        );

        // AJP-003: Asuransi 1,5jt & Cadangan Piutang Aging 1.497.000 (Koreksi Bab 10.3!)
        int64_t ajp3 = postJ("2026-11-30", "AJP-003", "EVT_AJP_PIUTANG", "AJP", 3,
              "AJP-003 Beban Asuransi (3/36 bln) & Penyisihan Piutang Aging (1% Blm JT Rp 47jt + 2,6% Telat Rp 39,5jt)",
              {{"6.1.3.01", "Beban Asuransi", 1500000, 0, "3 bulan x 500rb"},
               {"6.1.6.01", "Beban Kerugian Piutang", 1497000, 0, "470.000 + 1.027.000"},
               {"1.1.4.02", "Asuransi Dibayar di Muka", 0, 1500000, "Pengurang asuransi dimuka"},
               {"1.1.2.02", "Cadangan Kerugian Piutang", 0, 1497000, "Cadangan piutang akhir periode"}});
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, parameter_json, keterangan, is_asumsi, created_by) "
            "VALUES ('AJP-003', 1, '2026-11-30', 'ASURANSI_PIUTANG', ?, '{\"blm_jt\":47000000,\"telat\":39500000}', 'Asuransi & Aging Piutang Rp 1.497.000 (koreksi)', 0, ?)",
            ajp3, executedBy
        );

        // AJP-004: Bunga terutang 7,5jt & Reklasifikasi Utang Bank 40jt (asumsi Bab 10.6)
        int64_t ajp4 = postJ("2026-11-30", "AJP-004", "EVT_AJP_BUNGA_REKLAS", "AJP", 4,
              "AJP-004 Akrual Bunga Bank & Obligasi (Rp 7,5jt) + Reklasifikasi Bagian Lancar Utang Bank (Asumsi)",
              {{"6.2.1.01", "Beban Bunga", 7500000, 0, "Bank 6jt (3 bln) + Obligasi 1,5jt (2 bln)"},
               {"2.1.2.03", "Utang Bunga", 0, 7500000, "Bunga terutang akhir periode"},
               {"2.2.1.01", "Utang Bank", 40000000, 0, "Reklasifikasi bagian lancar 1 thn"},
               {"2.1.3.01", "Utang Jangka Pendek (Bagian Lancar Utang Bank)", 0, 40000000, "Angsuran pokok < 1 thn"}});
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, parameter_json, keterangan, is_asumsi, created_by) "
            "VALUES ('AJP-004', 1, '2026-11-30', 'BUNGA_REKLAS', ?, '{\"reklasifikasi\":40000000}', 'Bunga terutang & reklasifikasi utang bank (asumsi)', 1, ?)",
            ajp4, executedBy
        );

        // OPN-001: Stock Opname Tas & Peralatan Sekolah (selisih 1,2jt)
        trans->execSqlSync(
            "INSERT INTO tb_stock_opname (no_opname, tanggal, sku_id, kode_akun_persediaan, qty_sistem, qty_fisik, selisih_qty, selisih_nilai, status_opname, approved_by, keterangan, created_by) "
            "VALUES ('OPN-001', '2026-11-30', NULL, '1.1.3.03', 633, 593, -40, 1200000, 'APPROVED', ?, 'Selisih fisik stock opname Persediaan Tas & Peralatan Sekolah', ?)",
            executedBy, executedBy
        );
        int64_t ajpOpn = postJ("2026-11-30", "OPN-001", "EVT_STOCK_OPNAME", "STOCK_OPNAME", 1,
              "OPN-001 Penyesuaian selisih fisik stock opname Persediaan Tas & Peralatan Sekolah",
              {{"5.1.3.01", "Selisih Penyesuaian Persediaan", 1200000, 0, "Selisih kurang opname"},
               {"1.1.3.03", "Persediaan Tas & Peralatan Sekolah", 0, 1200000, "Koreksi saldo persediaan"}});
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, parameter_json, keterangan, is_asumsi, created_by) "
            "VALUES ('OPN-001', 1, '2026-11-30', 'STOCK_OPNAME', ?, '{}', 'Selisih fisik stock opname 1.1.3.03', 0, ?)",
            ajpOpn, executedBy
        );

        // U-16 / AJP-005: Penghentian Mesin Lama (Asumsi Bab 10.5)
        trans->execSqlSync(
            "INSERT INTO tb_aset_tetap (kode_aset, nama_aset, kelompok, kode_akun_aset, kode_akun_akum, tgl_perolehan, "
            "harga_perolehan, nilai_residu, masa_manfaat_tahun, kapasitas_total, metode_penyusutan, akumulasi_tercatat, status_aset, created_by) "
            "VALUES ('AST-08', 'Mesin Lama Dihentikan (Asumsi U-16)', 'PERALATAN', '1.2.1.04', '1.2.1.05', '2026-09-06', 2000000, 0, 0, 0, 'JAM_PEMAKAIAN', 500000, 'DIHENTIKAN', ?)",
            executedBy
        );
        int64_t ajp5 = postJ("2026-11-30", "AJP-005", "EVT_AJP_PENGHENTIAN", "AJP", 5,
              "U-16 / AJP-005 Penghentian mesin lama (asumsi - tidak ada di kronologi PDF)",
              {{"6.2.3.01", "Rugi/(Laba) Penghentian Aset Tetap", 1500000, 0, "Rugi penghentian mesin lama"},
               {"1.2.1.05", "Akumulasi Depresiasi Peralatan & Mesin", 500000, 0, "Hapus akumulasi mesin lama"},
               {"1.2.1.04", "Peralatan dan Mesin Jahit/Bordir", 0, 2000000, "Hapus harga perolehan mesin lama"}});
        trans->execSqlSync(
            "INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, parameter_json, keterangan, is_asumsi, created_by) "
            "VALUES ('AJP-005', 1, '2026-11-30', 'PENGHENTIAN_ASET', ?, '{\"cost\":2000000,\"akum\":500000}', 'Asumsi U-16: Penghentian mesin lama', 1, ?)",
            ajp5, executedBy
        );

        // Update akumulasi tercatat di tb_aset_tetap agar cocok dengan buku besar
        trans->execSqlSync("UPDATE tb_aset_tetap SET akumulasi_tercatat = 3000000 WHERE kode_aset = 'AST-02'");
        trans->execSqlSync("UPDATE tb_aset_tetap SET akumulasi_tercatat = 3000000 WHERE kode_aset = 'AST-03'");
        trans->execSqlSync("UPDATE tb_aset_tetap SET akumulasi_tercatat = 12000000 WHERE kode_aset = 'AST-04'");
        trans->execSqlSync("UPDATE tb_aset_tetap SET akumulasi_tercatat = 2000000 WHERE kode_aset = 'AST-05'");
        trans->execSqlSync("UPDATE tb_aset_tetap SET akumulasi_tercatat = 1500000 WHERE kode_aset = 'AST-06'");

        // ====================================================================
        // SEED LAYER STOK AWAL DEMO (Saldo akhir persis sama dengan Bab 12!)
        // 1.1.3.01 = 34.300.000 | 1.1.3.02 = 32.100.000 | 1.1.3.03 = 17.400.000
        // ====================================================================
        struct SeedLayer {
            int skuId;
            const char* tgl;
            int qty;
            int64_t harga;
            const char* batch;
        };
        const std::vector<SeedLayer> demoLayers = {
            // 1.1.3.01 Selective Costing -> total 34.300.000
            {1, "2026-11-02", 40, 250000, "BATCH-01-A"}, // 10.000.000
            {2, "2026-11-02", 35, 220000, "BATCH-02-A"}, //  7.700.000
            {3, "2026-10-03", 20, 320000, "BATCH-03-A"}, //  6.400.000
            {4, "2026-11-02", 25, 240000, "BATCH-04-A"}, //  6.000.000
            {5, "2026-10-03", 21, 200000, "BATCH-05-A"}, //  4.200.000

            // 1.1.3.02 FIFO -> total 32.100.000 (SKU-06,07,12 punya 2 layer untuk demo FIFO multi-layer)
            {6,  "2026-10-04", 40, 88000, "FIFO-06-1"},  //  3.520.000
            {6,  "2026-11-03", 30, 90000, "FIFO-06-2"},  //  2.700.000
            {7,  "2026-10-04", 50, 85000, "FIFO-07-1"},  //  4.250.000
            {7,  "2026-11-03", 20, 88000, "FIFO-07-2"},  //  1.760.000
            {8,  "2026-11-03", 55, 110000, "FIFO-08-1"}, //  6.050.000
            {9,  "2026-11-03", 40, 105000, "FIFO-09-1"}, //  4.200.000
            {10, "2026-11-03", 45, 20000, "FIFO-10-1"},  //    900.000 (<= ROP 50 -> trigger notifikasi ROP!)
            {11, "2026-11-03", 80, 45000, "FIFO-11-1"},  //  3.600.000
            {12, "2026-10-04", 24, 75000, "FIFO-12-1"},  //  1.800.000
            {12, "2026-11-03", 40, 83000, "FIFO-12-2"},  //  3.320.000

            // 1.1.3.03 Moving Average -> total 17.400.000
            {13, "2026-11-04", 40, 80000, "AVG-13"},     //  3.200.000
            {14, "2026-11-04", 30, 115000, "AVG-14"},    //  3.450.000
            {15, "2026-11-04", 108, 25000, "AVG-15"},    //  2.700.000
            {16, "2026-11-04", 100, 18000, "AVG-16"},    //  1.800.000
            {17, "2026-11-04", 120, 15000, "AVG-17"},    //  1.800.000
            {18, "2026-11-04", 100, 16000, "AVG-18"},    //  1.600.000
            {19, "2026-11-04", 75, 14000, "AVG-19"},     //  1.050.000
            {20, "2026-11-04", 60, 30000, "AVG-20"},     //  1.800.000
        };

        for (const auto& sl : demoLayers) {
            trans->execSqlSync(
                "INSERT INTO tb_stok_layer (sku_id, tgl_masuk, qty_awal, qty_sisa, harga_pokok, batch_seri, sumber_dok, created_by) "
                "VALUES (?, ?, ?, ?, ?, ?, 'SEED-DEMO', ?)",
                sl.skuId, sl.tgl, sl.qty, sl.qty, sl.harga, sl.batch, executedBy
            );
            int64_t val = static_cast<int64_t>(sl.qty) * sl.harga;
            trans->execSqlSync(
                "UPDATE tb_item SET stok_total = stok_total + ?, nilai_total = nilai_total + ? WHERE sku_id = ?",
                sl.qty, val, sl.skuId
            );
            auto itemRes = trans->execSqlSync("SELECT stok_total, nilai_total FROM tb_item WHERE sku_id = ?", sl.skuId);
            int saldoQty = itemRes[0]["stok_total"].as<int>();
            int64_t saldoNilai = itemRes[0]["nilai_total"].as<int64_t>();
            trans->execSqlSync(
                "INSERT INTO tb_kartu_stok_detail (sku_id, tanggal, no_bukti, jenis_mutasi, qty_masuk, qty_keluar, "
                "harga_satuan, total_nilai, saldo_qty, saldo_nilai, keterangan, created_by) "
                "VALUES (?, ?, ?, 'SALDO_AWAL', ?, 0, ?, ?, ?, ?, 'Saldo akhir demo sinkron laporan 30 Nov 2026', ?)",
                sl.skuId, sl.tgl, sl.batch, sl.qty, sl.harga, val, saldoQty, saldoNilai, executedBy
            );
        }

        // Cek ROP seluruh item dan buat draft SPP (mis. SKU-10 stok 45 <= ROP 50)
        for (int sku = 1; sku <= 20; ++sku) {
            DbJournalService::checkAndCreateRopSpp(trans, sku, executedBy);
        }

        result.success = true;
        result.journals_posted = jCount;
        result.message = "Impor 56 kejadian kronologi (termasuk U-16) dan layer stok demo berhasil.";
    } catch (const std::exception& ex) {
        trans->rollback();
        result.success = false;
        result.message = std::string("Gagal impor kronologi: ") + ex.what();
        DbJournalService::logError(db, "KRONOLOGI_IMPORTER", result.message, "{}", 0);
    }
    return result;
}

} // namespace semesta::service

