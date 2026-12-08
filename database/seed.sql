-- ============================================================================
-- Sistem Informasi Akuntansi EMKM - PT. Semesta Berbicara
-- Data Master Awal (COA, Vendor, Customer, Item SKU, User RBAC, Mapping Akun)
-- Password seluruh user demo: password123
-- ============================================================================

USE `semesta_berbicara`;

SET FOREIGN_KEY_CHECKS = 0;
TRUNCATE TABLE `tb_parameter_periode`;
TRUNCATE TABLE `tb_mapping_akun`;
TRUNCATE TABLE `tb_karyawan`;
TRUNCATE TABLE `tb_item`;
TRUNCATE TABLE `tb_customer`;
TRUNCATE TABLE `tb_vendor`;
TRUNCATE TABLE `tb_akun`;
TRUNCATE TABLE `tb_periode`;
TRUNCATE TABLE `tb_users_role`;
SET FOREIGN_KEY_CHECKS = 1;

-- 1. User RBAC (1 user = 1 role, pemisahan tugas)
-- Format hash: sha256$<salt>$<sha256(salt:password)>
INSERT INTO `tb_users_role` (`user_id`, `username`, `password_hash`, `full_name`, `role_code`, `is_active`, `created_by`) VALUES
(1, 'purch',   'sha256$sb2026_purch$4d5b597266d12de09ff03517984dbffa56f652aed0a941de7cc0a8bbc295a939',   'Rina Wijaya (Admin Pembelian)',         'ROLE_PURCH',   1, 'SYSTEM'),
(2, 'sales',   'sha256$sb2026_sales$4601f151705208e41ccc335e007caea30b5cdc02bbfab9877a53b0481a4b04cf',   'Budi Santoso (Admin Penjualan)',        'ROLE_SALES',   1, 'SYSTEM'),
(3, 'wh',      'sha256$sb2026_wh$5aed223c263de659a0ae0fd7a645c5f13cfead357d9af576e4148072015ca499',      'Sari Kusuma (Kepala Gudang & Perajin)', 'ROLE_WH',      1, 'SYSTEM'),
(4, 'cashier', 'sha256$sb2026_cashier$668f1d24234a52d8e93de63057c1143cc0461def0033626d01ec26004f0b0baf', 'Andi Pratama (Kasir & Piutang)',        'ROLE_CASHIER', 1, 'SYSTEM'),
(5, 'acc',     'sha256$sb2026_acc$686dfb0a3a98aaac76b7e1eeaaf75176265823e205db60a47cd6f095455509ff',     'Dina Hartati (Bagian Akuntansi)',       'ROLE_ACC',     1, 'SYSTEM'),
(6, 'hr',      'sha256$sb2026_hr$4a3105830bf0c912090f56eef4c19b3ef052ffb5ea04cc5c78752e55feb8ad7a',      'Dewi Lestari (Admin HRD & Operasional)','ROLE_HR',      1, 'SYSTEM');

-- 2. Periode Akuntansi Berjalan (01 Sep - 30 Nov 2026)
INSERT INTO `tb_periode` (`periode_id`, `bulan_tahun`, `tgl_mulai`, `tgl_selesai`, `status_periode`, `created_by`) VALUES
(1, '01 Sep - 30 Nov 2026', '2026-09-01', '2026-11-30', 'OPEN', 'SYSTEM');

INSERT INTO `tb_parameter_periode` (`periode_id`, `jam_mesin_pakai`, `dasar_penyusutan_mesin`, `sda_kg_realisasi`, `reklasifikasi_utang_bank`, `diskon_tunai_p16_18_aktif`, `updated_by`) VALUES
(1, 600, 60000000, 1000, 40000000, 0, 'SYSTEM');

-- 3. Bagan Akun (Chart of Accounts - 49 Akun SAK EMKM)
INSERT INTO `tb_akun` (`kode_akun`, `nama_akun`, `kategori`, `saldo_normal`, `keterangan`) VALUES
('1.1.1.01', 'Kas dan Bank', 'ASET', 'D', 'Kas di brankas utama dan rekening giro operasional bank'),
('1.1.1.02', 'Kas Kecil', 'ASET', 'D', 'Dana kas kecil operasional harian (sistem Imprest)'),
('1.1.2.01', 'Piutang Dagang', 'ASET', 'D', 'Tagihan penjualan kredit sepatu, sandal, tas, dan jasa'),
('1.1.2.02', 'Cadangan Kerugian Piutang', 'ASET', 'K', 'Penyisihan piutang tak tertagih berdasarkan umur piutang'),
('1.1.3.01', 'Persediaan Sepatu Kulit & Khusus', 'ASET', 'D', 'Pencatatan persediaan metode Selective Costing'),
('1.1.3.02', 'Persediaan Sepatu Sekolah & Sandal', 'ASET', 'D', 'Pencatatan persediaan metode FIFO'),
('1.1.3.03', 'Persediaan Tas & Peralatan Sekolah', 'ASET', 'D', 'Pencatatan persediaan metode Moving Average'),
('1.1.4.01', 'Perlengkapan Toko & Reparasi', 'ASET', 'D', 'Bahan habis pakai administrasi, benang, sol, dan lem'),
('1.1.4.02', 'Asuransi Dibayar di Muka', 'ASET', 'D', 'Pembayaran premi asuransi untuk masa 3 tahun (36 bulan)'),
('1.2.1.01', 'Tanah', 'ASET', 'D', 'Harga beli tanah dan biaya pengolahan hingga siap pakai'),
('1.2.1.02', 'Gedung dan Bangunan', 'ASET', 'D', 'Bangunan toko, gudang, dan ruang reparasi'),
('1.2.1.03', 'Akumulasi Depresiasi Gedung dan Bangunan', 'ASET', 'K', 'Akumulasi penyusutan gedung dan bangunan (Garis Lurus)'),
('1.2.1.04', 'Peralatan dan Mesin Jahit/Bordir', 'ASET', 'D', 'Mesin jahit sol sepatu, mesin bordir, dan peralatan toko'),
('1.2.1.05', 'Akumulasi Depresiasi Peralatan & Mesin', 'ASET', 'K', 'Akumulasi penyusutan peralatan & mesin (Jam Pemakaian)'),
('1.2.1.06', 'Kendaraan', 'ASET', 'D', 'Kendaraan pengiriman distribusi barang dagangan'),
('1.2.1.07', 'Akumulasi Depresiasi Kendaraan', 'ASET', 'K', 'Akumulasi penyusutan kendaraan (Saldo Menurun Ganda)'),
('1.2.2.01', 'Sumber Daya Alam', 'ASET', 'D', 'Hak pemanfaatan lahan sumber daya alam karet'),
('1.2.2.02', 'Akumulasi Deplesi Sumber Daya Alam', 'ASET', 'K', 'Akumulasi deplesi periodik sumber daya alam'),
('1.2.3.01', 'Hak Merek Dagang dan Lisensi', 'ASET', 'D', 'Hak merek dagang dan lisensi sistem informasi'),
('1.2.3.02', 'Akumulasi Amortisasi Hak Merek Dagang & Lisensi', 'ASET', 'K', 'Akumulasi amortisasi merek dagang dan lisensi'),
('2.1.1.01', 'Utang Dagang', 'LIABILITAS', 'K', 'Utang pembelian barang dagangan dan perlengkapan'),
('2.1.2.01', 'Utang Gaji dan Upah', 'LIABILITAS', 'K', 'Utang upah langsung perajin dan gaji karyawan terutang'),
('2.1.2.03', 'Utang Bunga', 'LIABILITAS', 'K', 'Bunga pinjaman bank dan bunga obligasi terutang'),
('2.1.3.01', 'Utang Jangka Pendek (Bagian Lancar Utang Bank)', 'LIABILITAS', 'K', 'Angsuran pokok utang bank jatuh tempo kurang dari 1 tahun'),
('2.2.1.01', 'Utang Bank', 'LIABILITAS', 'K', 'Kredit investasi jangka panjang dari bank'),
('2.2.2.01', 'Utang Obligasi', 'LIABILITAS', 'K', 'Kewajiban pokok surat utang obligasi'),
('3.1.1.01', 'Modal Saham', 'EKUITAS', 'K', 'Setoran modal pendirian dan penerbitan saham'),
('3.1.2.01', 'Saldo Laba', 'EKUITAS', 'K', 'Akumulasi laba ditahan perusahaan'),
('3.1.3.01', 'Dividen', 'EKUITAS', 'D', 'Pembagian laba kepada pemegang saham'),
('4.1.1.01', 'Penjualan', 'PENDAPATAN', 'K', 'Penjualan tunai dan kredit sepatu, sandal, serta peralatan sekolah'),
('4.1.2.01', 'Pendapatan Jasa Reparasi & Bordir', 'PENDAPATAN', 'K', 'Pendapatan jasa perbaikan sepatu dan bordir perlengkapan sekolah'),
('4.1.3.01', 'Retur Penjualan', 'PENDAPATAN', 'D', 'Pengembalian barang dagangan dari pelanggan'),
('4.1.3.02', 'Diskon Penjualan', 'PENDAPATAN', 'D', 'Potongan harga bagi pelanggan yang melunasi tepat waktu'),
('4.2.1.01', 'Pendapatan Denda Keterlambatan', 'PENDAPATAN', 'K', 'Denda yang dikenakan atas keterlambatan bayar pembeli'),
('5.1.1.01', 'Harga Pokok Penjualan', 'HPP', 'D', 'Beban pokok barang dagangan yang terjual'),
('5.1.3.01', 'Selisih Penyesuaian Persediaan', 'HPP', 'D/K', 'Selisih hasil perhitungan fisik persediaan akhir'),
('6.1.1.01', 'Beban Gaji dan Upah', 'BEBAN', 'D', 'Upah langsung perajin reparasi/bordir dan gaji staf tetap'),
('6.1.2.01', 'Beban Notaris', 'BEBAN', 'D', 'Biaya pembuatan akta dan legalitas perusahaan'),
('6.1.2.02', 'Beban Perijinan', 'BEBAN', 'D', 'Biaya pengurusan izin usaha dan operasional'),
('6.1.3.01', 'Beban Asuransi', 'BEBAN', 'D', 'Beban asuransi yang telah jatuh tempo pada periode ini'),
('6.1.4.01', 'Beban Pengiriman', 'BEBAN', 'D', 'Biaya pengiriman barang ke lokasi pembeli'),
('6.1.5.01', 'Beban Perlengkapan', 'BEBAN', 'D', 'Pemakaian perlengkapan toko dan reparasi'),
('6.1.6.01', 'Beban Kerugian Piutang', 'BEBAN', 'D', 'Beban penyisihan piutang ragu-ragu'),
('6.1.7.01', 'Beban Depresiasi Aset Tetap', 'BEBAN', 'D', 'Penyusutan gedung dan bangunan, peralatan, mesin, serta kendaraan'),
('6.1.7.02', 'Beban Deplesi Sumber Daya Alam', 'BEBAN', 'D', 'Alokasi biaya perolehan sumber daya alam'),
('6.1.7.03', 'Beban Amortisasi Hak Merek Dagang & Lisensi', 'BEBAN', 'D', 'Alokasi biaya perolehan hak merek dagang dan lisensi'),
('6.2.1.01', 'Beban Bunga', 'BEBAN', 'D', 'Bunga pinjaman bank dan bunga obligasi'),
('6.2.2.01', 'Beban Denda Keterlambatan', 'BEBAN', 'D', 'Denda keterlambatan pembayaran utang ke pemasok'),
('6.2.3.01', 'Rugi/(Laba) Penghentian Aset Tetap', 'BEBAN', 'D/K', 'Selisih nilai buku saat penghentian/pelepasan aset tetap');

-- 4. Data Master Vendor (V-01 s.d. V-20)
INSERT INTO `tb_vendor` (`vendor_id`, `kode_vendor`, `nama_vendor`, `termin`) VALUES
(1,  'V-01', 'PT. Kulit Nusantara Abadi',       '2/10,n/30'),
(2,  'V-02', 'CV. Alas Kaki Prima',             '2/10,n/30'),
(3,  'V-03', 'UD. Karya Sepatu Cibaduyut',      'n/30'),
(4,  'V-04', 'PT. Langkah Pelajar Indonesia',   '2/10,n/30'),
(5,  'V-05', 'CV. Mandiri Sandal Jaya',         '2/10,n/30'),
(6,  'V-06', 'PT. Karet Empuk Sentosa',         '2/10,n/30'),
(7,  'V-07', 'CV. Ransel Juara Bandung',        '2/10,n/30'),
(8,  'V-08', 'PT. Pena & Buku Cerdas',          'n/15'),
(9,  'V-09', 'UD. Konveksi Tas Sekolah Makmur', 'n/30'),
(10, 'V-10', 'CV. Aksesoris Pelajar Sejahtera', 'n/30'),
(11, 'V-11', 'PT. Sol & Lem Sepatu Kuat',       'Tunai/COD'),
(12, 'V-12', 'UD. Benang Bordir Warna Indah',   'Tunai/COD'),
(13, 'V-13', 'CV. Mesin Jahit Industri Solo',   'Tunai/COD'),
(14, 'V-14', 'PT. Otomotif Niaga Java',         'Kredit Bank'),
(15, 'V-15', 'CV. Bangun Karya Konstruksi',     'Kredit Bank'),
(16, 'V-16', 'PT. Perkebunan Karet Merapi',     'Tunai/COD'),
(17, 'V-17', 'CV. Digital Software Akuntansi',  'Tunai/COD'),
(18, 'V-18', 'UD. Kertas & Kemasan Karton',     'n/30'),
(19, 'V-19', 'CV. Ekspedisi Kilat Trans',       'Tunai/COD'),
(20, 'V-20', 'PT. Peralatan Toko Modern',       'Tunai/COD');

-- 5. Data Master Customer (C-01 s.d. C-20)
INSERT INTO `tb_customer` (`customer_id`, `kode_customer`, `nama_customer`, `termin`) VALUES
(1,  'C-01', 'SD Negeri 01 Surakarta',              '2/10,n/30'),
(2,  'C-02', 'SMP Negeri 04 Surakarta',             '2/10,n/30'),
(3,  'C-03', 'SMA Negeri 01 Karanganyar',           'n/30'),
(4,  'C-04', 'Toko Sepatu Ceria Boyolali',          '2/10,n/30'),
(5,  'C-05', 'Koperasi Sekolah Al-Azhar Solo',      '2/10,n/30'),
(6,  'C-06', 'Toko Tas & Sepatu Bintang Sukoharjo', 'n/30'),
(7,  'C-07', 'Yayasan Pendidikan Pelita Harapan',   '2/10,n/30'),
(8,  'C-08', 'SMK Muhammadiyah 02 Solo',            'n/30'),
(9,  'C-09', 'CV. Mitra Seragam Nusantara',         '2/10,n/30'),
(10, 'C-10', 'Toko Ritel Langkah Maju Klaten',      'n/30'),
(11, 'C-11', 'SD Islam Terpadu Nur Hidayah',        '2/10,n/30'),
(12, 'C-12', 'Toko Perlengkapan Sekolah Laris',     '2/10,n/30'),
(13, 'C-13', 'Pondok Pesantren Modern Assalam',     'n/30'),
(14, 'C-14', 'Toko Sepatu Gaya Baru Sragen',        '2/10,n/30'),
(15, 'C-15', 'Dinas Pendidikan Kabupaten',          'n/30'),
(16, 'C-16', 'Koperasi Pegawai Pemkot Solo',        '2/10,n/30'),
(17, 'C-17', 'Toko Sandang Pangan Wonogiri',        'n/30'),
(18, 'C-18', 'SMA Kristen 01 Surakarta',            '2/10,n/30'),
(19, 'C-19', 'Toko Grosir Sepatu Pasar Klewer',     '2/10,n/30'),
(20, 'C-20', 'Pelanggan Tunai Ritel Harian',        'Tunai');

-- 6. Data Master Item Persediaan (SKU-01 s.d. SKU-20)
INSERT INTO `tb_item` (`sku_id`, `kode_sku`, `nama_item`, `metode_valuasi`, `kode_akun_persediaan`, `rop`, `hpp_standar`, `harga_jual`) VALUES
(1,  'SKU-01', 'Sepatu Pantofel Kulit Pria Seri A1',              'SELECTIVE',      '1.1.3.01', 15, 250000, 375000),
(2,  'SKU-02', 'Sepatu Pantofel Kulit Wanita Seri B1',            'SELECTIVE',      '1.1.3.01', 15, 220000, 330000),
(3,  'SKU-03', 'Sepatu Boots Safety Kulit Seri C1',               'SELECTIVE',      '1.1.3.01', 10, 320000, 480000),
(4,  'SKU-04', 'Sepatu Loafer Kulit Suede Seri D1',               'SELECTIVE',      '1.1.3.01', 12, 240000, 360000),
(5,  'SKU-05', 'Sepatu Paskibra Kulit Putih Seri E1',             'SELECTIVE',      '1.1.3.01', 20, 200000, 300000),
(6,  'SKU-06', 'Sepatu Sekolah Hitam Tali SD/SMP',                'FIFO',           '1.1.3.02', 40,  90000, 140000),
(7,  'SKU-07', 'Sepatu Sekolah Perekat Hitam Putih',              'FIFO',           '1.1.3.02', 40,  85000, 130000),
(8,  'SKU-08', 'Sepatu Olahraga Sekolah Putih Biru',              'FIFO',           '1.1.3.02', 30, 110000, 170000),
(9,  'SKU-09', 'Sepatu Kets Kanvas SMA',                          'FIFO',           '1.1.3.02', 30, 105000, 160000),
(10, 'SKU-10', 'Sandal Jepit Karet Harian Dewasa',                'FIFO',           '1.1.3.02', 50,  20000,  35000),
(11, 'SKU-11', 'Sandal Selop Santai Pria',                        'FIFO',           '1.1.3.02', 35,  45000,  75000),
(12, 'SKU-12', 'Sandal Gunung Outdoor Anak & Remaja',             'FIFO',           '1.1.3.02', 25,  75000, 120000),
(13, 'SKU-13', 'Tas Ransel Sekolah SD Karakter',                  'MOVING_AVERAGE', '1.1.3.03', 30,  80000, 125000),
(14, 'SKU-14', 'Tas Ransel Laptop SMP/SMA Anti Air',              'MOVING_AVERAGE', '1.1.3.03', 25, 115000, 180000),
(15, 'SKU-15', 'Paket Buku Tulis Isi 10 + Sampul',                'MOVING_AVERAGE', '1.1.3.03', 60,  25000,  40000),
(16, 'SKU-16', 'Tempat Pensil Magnetik & Alat Tulis',             'MOVING_AVERAGE', '1.1.3.03', 50,  18000,  30000),
(17, 'SKU-17', 'Kaos Kaki Sekolah Putih Hitam (3 Pasang)',        'MOVING_AVERAGE', '1.1.3.03', 60,  15000,  25000),
(18, 'SKU-18', 'Ikat Pinggang Logo SD/SMP/SMA',                   'MOVING_AVERAGE', '1.1.3.03', 45,  16000,  28000),
(19, 'SKU-19', 'Topi & Dasi Seragam Sekolah Set',                 'MOVING_AVERAGE', '1.1.3.03', 45,  14000,  25000),
(20, 'SKU-20', 'Botol Minum & Kotak Bekal Sekolah Set',           'MOVING_AVERAGE', '1.1.3.03', 35,  30000,  50000);

-- 7. Master Karyawan (Perajin & Staf untuk Subsistem Penggajian)
INSERT INTO `tb_karyawan` (`karyawan_id`, `nik`, `nama`, `jabatan`, `tipe`, `tarif_jam`, `gaji_tetap`) VALUES
(1, 'EMP-01', 'Slamet Riyadi',   'Perajin Jahit Sol Sepatu', 'PERAJIN', 25000, 0),
(2, 'EMP-02', 'Taufik Hidayat',  'Perajin Reparasi Kulit',   'PERAJIN', 25000, 0),
(3, 'EMP-03', 'Wulan Dari',      'Operator Mesin Bordir',    'PERAJIN', 25000, 0),
(4, 'EMP-04', 'Bagas Kara',      'Operator Bordir Seragam',  'PERAJIN', 25000, 0),
(5, 'EMP-05', 'Rina Wijaya',     'Admin Pembelian',          'STAF',    0, 4500000),
(6, 'EMP-06', 'Budi Santoso',    'Admin Penjualan',          'STAF',    0, 4500000),
(7, 'EMP-07', 'Sari Kusuma',     'Kepala Gudang',            'STAF',    0, 5000000),
(8, 'EMP-08', 'Dina Hartati',    'Bagian Akuntansi',         'STAF',    0, 4000000);

-- 8. Tabel Mapping Kode Akun Otomatis (Mencakup SEMUA event sistem sesuai Bab 8.3)
INSERT INTO `tb_mapping_akun` (`kode_event`, `nama_event`, `akun_debit`, `akun_kredit`, `kondisi`) VALUES
('EVT_PO_KREDIT',        'Pembelian Barang Kredit (3-Way Match)',       '1.1.3.01/02/03',            '2.1.1.01',                 'Status DITERIMA (PO + LPB + Faktur)'),
('EVT_PO_TUNAI',         'Pembelian Barang Tunai Seketika',             '1.1.3.01/02/03',            '1.1.1.01',                 'Pembayaran kas/bank langsung'),
('EVT_RETUR_BELI',       'Retur Pembelian (Memo Debit)',                '2.1.1.01',                  '1.1.3.01/02/03',           'Barang cacat saat LPB'),
('EVT_BKK_UTANG',        'Pelunasan Utang Normal',                      '2.1.1.01',                  '1.1.1.01',                 'Pelunasan tanpa diskon/denda'),
('EVT_BKK_UTANG_DISKON', 'Pelunasan Utang Masa Diskon 2/10',            '2.1.1.01',                  '1.1.1.01,1.1.3.01/02/03',  'Diskon 2% kurangi nilai persediaan'),
('EVT_BKK_UTANG_DENDA',  'Pelunasan Utang Lewat Jatuh Tempo',           '2.1.1.01,6.2.2.01',         '1.1.1.01',                 'Tambah Beban Denda Keterlambatan'),
('EVT_KK_BENTUK',        'Pembentukan Dana Kas Kecil Imprest',          '1.1.1.02',                  '1.1.1.01',                 'Dana tetap Rp 5.000.000'),
('EVT_KK_ISI_ULANG',     'Pengisian Kembali Kas Kecil Imprest',         '6.1.4.01,6.1.5.01',         '1.1.1.01',                 'Pengeluaran <= Rp 750.000/trx'),
('EVT_BELI_ASET',        'Pengadaan Aset Tetap & Perlengkapan',         '1.2.1.xx,1.1.4.01',         '1.1.1.01,2.2.1.01',        'Tunai &/atau Kredit Bank'),
('EVT_OVERHAUL',         'Kapitalisasi Overhaul Mesin',                 '1.2.1.04',                  '1.1.1.01',                 'Menambah masa manfaat mesin'),
('EVT_SDA_MEREK',        'Pengakuan SDA & Hak Merek/Lisensi',           '1.2.2.01,1.2.3.01',         '1.1.1.01',                 'Perolehan hak lahan & merek'),
('EVT_PENDIRIAN',        'Biaya Pendirian & Asuransi Dibayar di Muka',  '6.1.2.01,6.1.2.02,1.1.4.02','1.1.1.01',                 'Akta notaris, izin, asuransi 36 bln'),
('EVT_SO_KREDIT',        'Penjualan Kredit & Pengakuan HPP',            '1.1.2.01,5.1.1.01',         '4.1.1.01,1.1.3.01/02/03',  'Status TERKIRIM (FJ + SJ)'),
('EVT_SO_TUNAI',         'Penjualan Tunai & Pengakuan HPP',             '1.1.1.01,5.1.1.01',         '4.1.1.01,1.1.3.01/02/03',  'Cash Sales (Kasir)'),
('EVT_RETUR_JUAL',       'Retur Penjualan (Memo Kredit) & Balik HPP',   '4.1.3.01,1.1.3.01/02/03',  '1.1.2.01,5.1.1.01',        'Pengembalian barang pelanggan'),
('EVT_BKM_NORMAL',       'Pelunasan Piutang Penuh Tanpa Diskon',        '1.1.1.01',                  '1.1.2.01',                 'Termin n/30 atau lewat 10 hr <= JT'),
('EVT_BKM_DISKON',       'Pelunasan Piutang Masa Diskon 2/10',          '1.1.1.01,4.1.3.02',         '1.1.2.01',                 'Lunas penuh <= 10 hari termin 2/10'),
('EVT_BKM_DENDA',        'Pelunasan Piutang Terlambat (Denda 1,5%)',    '1.1.1.01',                  '1.1.2.01,4.2.1.01',        'tgl_bayar > jatuh_tempo'),
('EVT_BKM_PARSIAL',      'Pelunasan Piutang Sebagian',                  '1.1.1.01',                  '1.1.2.01',                 'nominal_bayar < sisa_ar dalam JT'),
('EVT_HAPUS_PIUTANG',    'Penghapusan Piutang Tak Tertagih',            '1.1.2.02',                  '1.1.2.01',                 'Persetujuan ROLE_ACC'),
('EVT_PULIH_PIUTANG',    'Pemulihan Piutang Dihapuskan & Kas Masuk',    '1.1.2.01,1.1.1.01',         '1.1.2.02,1.1.2.01',        'Jurnal balik + penerimaan kas'),
('EVT_SPB_BAHAN',        'Pemakaian Perlengkapan Reparasi & Bordir',    '6.1.5.01',                  '1.1.4.01',                 'Surat Permintaan Bahan (SPB)'),
('EVT_JASA_REPARASI',    'Pengakuan Pendapatan Jasa Reparasi & Bordir', '1.1.1.01',                  '4.1.2.01',                 'Penyelesaian SPK jasa'),
('EVT_STOCK_OPNAME',     'Penyesuaian Selisih Fisik Stock Opname',      '5.1.3.01',                  '1.1.3.01/02/03',           'Selisih fisik vs sistem (OPN-)'),
('EVT_PAYROLL_TUNAI',    'Pembayaran Gaji & Upah Tunai',                '6.1.1.01',                  '1.1.1.01',                 'Akun tunggal upah perajin & gaji staf'),
('EVT_PAYROLL_AKRUAL',   'Pengakuan Akrual Utang Gaji & Upah',          '6.1.1.01',                  '2.1.2.01',                 'Akrual akhir bulan'),
('EVT_PAYROLL_LUNAS',    'Pelunasan Utang Gaji & Upah',                 '2.1.2.01',                  '1.1.1.01',                 'Pembayaran utang gaji terutang'),
('EVT_MODAL_SAHAM',      'Setoran Modal & Penerbitan Saham Tambahan',   '1.1.1.01',                  '3.1.1.01',                 'Pendanaan ekuitas pemilik'),
('EVT_DIVIDEN',          'Pembagian Dividen Tunai',                     '3.1.3.01',                  '1.1.1.01',                 'Pembagian ke pemegang saham'),
('EVT_OBLIGASI_TERBIT',  'Penerbitan Utang Obligasi',                   '1.1.1.01',                  '2.2.2.01',                 'Kupon 9%/tahun'),
('EVT_OBLIGASI_LUNAS',   'Pelunasan Sebagian Pokok Obligasi',           '2.2.2.01',                  '1.1.1.01',                 'Pelunasan pokok surat utang'),
('EVT_AJP_DEPRESIASI',   'AJP Depresiasi Aset Tetap (3 Metode)',        '6.1.7.01',                  '1.2.1.03,1.2.1.05,1.2.1.07','Gedung GL, Mesin Jam, Kendaraan DDB'),
('EVT_AJP_DEPLESI_AMORT','AJP Deplesi SDA & Amortisasi Merek',          '6.1.7.02,6.1.7.03',         '1.2.2.02,1.2.3.02',        'Unit produksi SDA & GL Merek'),
('EVT_AJP_ASURANSI',     'AJP Beban Asuransi Jatuh Tempo',              '6.1.3.01',                  '1.1.4.02',                 '3/36 bulan dari premi'),
('EVT_AJP_PIUTANG',      'AJP Penyisihan Kerugian Piutang (Aging)',     '6.1.6.01',                  '1.1.2.02',                 '1% Blm JT + 2,6% Menunggak 1-30 hr'),
('EVT_AJP_BUNGA_REKLAS', 'AJP Bunga Terutang & Reklasifikasi Bank',     '6.2.1.01,2.2.1.01',         '2.1.2.03,2.1.3.01',        'Bunga bank 12% & obligasi 9% + bagian lancar'),
('EVT_AJP_PENGHENTIAN',  'AJP Penghentian Aset Tetap (Mesin Lama)',     '6.2.3.01,1.2.1.05',         '1.2.1.04',                 'Pelepasan aset & rugi/laba'),
('EVT_JURNAL_PENUTUP',   'Jurnal Penutup Akhir Periode (Closing)',      '4.x,3.1.2.01',              '5.x,6.x,3.1.3.01,3.1.2.01','Nol-kan nominal & tutup ke Saldo Laba');

