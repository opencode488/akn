-- ============================================================================
-- Sistem Informasi Akuntansi EMKM - PT. Semesta Berbicara
-- Database Schema (MySQL / MariaDB InnoDB, utf8mb4)
-- Periode Berjalan: 01 September - 30 November 2026 (Non-PKP, SAK EMKM)
-- ============================================================================

CREATE DATABASE IF NOT EXISTS `semesta_berbicara`
  CHARACTER SET utf8mb4
  COLLATE utf8mb4_unicode_ci;

USE `semesta_berbicara`;

SET FOREIGN_KEY_CHECKS = 0;

DROP VIEW IF EXISTS `tb_buku_besar`;
DROP TABLE IF EXISTS `tb_log_error`;
DROP TABLE IF EXISTS `tb_arsip_laporan`;
DROP TABLE IF EXISTS `tb_parameter_periode`;
DROP TABLE IF EXISTS `tb_spp_draft`;
DROP TABLE IF EXISTS `tb_jurnal_penyesuaian`;
DROP TABLE IF EXISTS `tb_jurnal_detail`;
DROP TABLE IF EXISTS `tb_jurnal_umum`;
DROP TABLE IF EXISTS `tb_mapping_akun`;
DROP TABLE IF EXISTS `tb_ekuitas`;
DROP TABLE IF EXISTS `tb_utang_gaji`;
DROP TABLE IF EXISTS `tb_penggajian`;
DROP TABLE IF EXISTS `tb_absensi_jam_kerja`;
DROP TABLE IF EXISTS `tb_karyawan`;
DROP TABLE IF EXISTS `tb_stock_opname`;
DROP TABLE IF EXISTS `tb_produksi_reparasi`;
DROP TABLE IF EXISTS `tb_kas_kecil`;
DROP TABLE IF EXISTS `tb_aset_tetap`;
DROP TABLE IF EXISTS `tb_pelunasan`;
DROP TABLE IF EXISTS `tb_retur`;
DROP TABLE IF EXISTS `tb_hpp`;
DROP TABLE IF EXISTS `tb_penjualan_detail`;
DROP TABLE IF EXISTS `tb_penjualan`;
DROP TABLE IF EXISTS `tb_pembelian_detail`;
DROP TABLE IF EXISTS `tb_pembelian`;
DROP TABLE IF EXISTS `tb_kartu_stok_detail`;
DROP TABLE IF EXISTS `tb_stok_layer`;
DROP TABLE IF EXISTS `tb_item`;
DROP TABLE IF EXISTS `tb_customer`;
DROP TABLE IF EXISTS `tb_vendor`;
DROP TABLE IF EXISTS `tb_akun`;
DROP TABLE IF EXISTS `tb_periode`;
DROP TABLE IF EXISTS `tb_sessions`;
DROP TABLE IF EXISTS `tb_users_role`;

SET FOREIGN_KEY_CHECKS = 1;

-- 1. Pengguna & RBAC (Pemisahan tugas: 1 user = 1 role)
CREATE TABLE `tb_users_role` (
  `user_id` INT AUTO_INCREMENT PRIMARY KEY,
  `username` VARCHAR(50) NOT NULL UNIQUE,
  `password_hash` VARCHAR(255) NOT NULL,
  `full_name` VARCHAR(100) NOT NULL,
  `role_code` ENUM('ROLE_PURCH','ROLE_SALES','ROLE_WH','ROLE_CASHIER','ROLE_ACC','ROLE_HR') NOT NULL,
  `is_active` TINYINT(1) NOT NULL DEFAULT 1,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 2. Sesi Login
CREATE TABLE `tb_sessions` (
  `session_id` INT AUTO_INCREMENT PRIMARY KEY,
  `token` VARCHAR(128) NOT NULL UNIQUE,
  `user_id` INT NOT NULL,
  `expires_at` DATETIME NOT NULL,
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_session_user` FOREIGN KEY (`user_id`) REFERENCES `tb_users_role`(`user_id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 3. Periode Akuntansi
CREATE TABLE `tb_periode` (
  `periode_id` INT AUTO_INCREMENT PRIMARY KEY,
  `bulan_tahun` VARCHAR(50) NOT NULL,
  `tgl_mulai` DATE NOT NULL,
  `tgl_selesai` DATE NOT NULL,
  `status_periode` ENUM('OPEN','CLOSED') NOT NULL DEFAULT 'OPEN',
  `closed_by` VARCHAR(50) NULL,
  `closed_at` DATETIME NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 4. Bagan Akun (Chart of Accounts)
CREATE TABLE `tb_akun` (
  `kode_akun` VARCHAR(20) PRIMARY KEY,
  `nama_akun` VARCHAR(120) NOT NULL,
  `kategori` ENUM('ASET','LIABILITAS','EKUITAS','PENDAPATAN','HPP','BEBAN') NOT NULL,
  `saldo_normal` ENUM('D','K','D/K') NOT NULL,
  `keterangan` VARCHAR(255) NULL,
  `is_active` TINYINT(1) NOT NULL DEFAULT 1,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 5. Master Vendor / Pemasok
CREATE TABLE `tb_vendor` (
  `vendor_id` INT AUTO_INCREMENT PRIMARY KEY,
  `kode_vendor` VARCHAR(10) NOT NULL UNIQUE,
  `nama_vendor` VARCHAR(120) NOT NULL,
  `termin` VARCHAR(30) NOT NULL,
  `alamat` VARCHAR(200) NULL DEFAULT 'Surakarta & Sekitarnya',
  `telepon` VARCHAR(30) NULL DEFAULT '-',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 6. Master Customer / Pelanggan
CREATE TABLE `tb_customer` (
  `customer_id` INT AUTO_INCREMENT PRIMARY KEY,
  `kode_customer` VARCHAR(10) NOT NULL UNIQUE,
  `nama_customer` VARCHAR(120) NOT NULL,
  `termin` VARCHAR(30) NOT NULL,
  `alamat` VARCHAR(200) NULL DEFAULT 'Surakarta & Sekitarnya',
  `telepon` VARCHAR(30) NULL DEFAULT '-',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 7. Master Item Persediaan (20 SKU, 3 Metode)
CREATE TABLE `tb_item` (
  `sku_id` INT AUTO_INCREMENT PRIMARY KEY,
  `kode_sku` VARCHAR(15) NOT NULL UNIQUE,
  `nama_item` VARCHAR(150) NOT NULL,
  `metode_valuasi` ENUM('SELECTIVE','FIFO','MOVING_AVERAGE') NOT NULL,
  `kode_akun_persediaan` VARCHAR(20) NOT NULL,
  `rop` INT NOT NULL DEFAULT 0,
  `hpp_standar` BIGINT NOT NULL DEFAULT 0,
  `harga_jual` BIGINT NOT NULL DEFAULT 0,
  `stok_total` INT NOT NULL DEFAULT 0,
  `nilai_total` BIGINT NOT NULL DEFAULT 0,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_item_akun` FOREIGN KEY (`kode_akun_persediaan`) REFERENCES `tb_akun`(`kode_akun`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 8. Layer Stok (Selective Costing per Batch/Seri, FIFO per kedatangan, Moving Average pool)
CREATE TABLE `tb_stok_layer` (
  `layer_id` INT AUTO_INCREMENT PRIMARY KEY,
  `sku_id` INT NOT NULL,
  `tgl_masuk` DATE NOT NULL,
  `qty_awal` INT NOT NULL,
  `qty_sisa` INT NOT NULL,
  `harga_pokok` BIGINT NOT NULL,
  `batch_seri` VARCHAR(60) NULL,
  `sumber_dok` VARCHAR(60) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_layer_sku` FOREIGN KEY (`sku_id`) REFERENCES `tb_item`(`sku_id`),
  INDEX `idx_layer_fifo` (`sku_id`, `tgl_masuk`, `layer_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 9. Kartu Stok Digital Detail
CREATE TABLE `tb_kartu_stok_detail` (
  `kartu_id` INT AUTO_INCREMENT PRIMARY KEY,
  `sku_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `no_bukti` VARCHAR(50) NOT NULL,
  `jenis_mutasi` ENUM('MASUK','KELUAR','RETUR_BELI','RETUR_JUAL','OPNAME','PENYESUAIAN','SALDO_AWAL') NOT NULL,
  `qty_masuk` INT NOT NULL DEFAULT 0,
  `qty_keluar` INT NOT NULL DEFAULT 0,
  `harga_satuan` BIGINT NOT NULL DEFAULT 0,
  `total_nilai` BIGINT NOT NULL DEFAULT 0,
  `saldo_qty` INT NOT NULL DEFAULT 0,
  `saldo_nilai` BIGINT NOT NULL DEFAULT 0,
  `keterangan` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_kartu_sku` FOREIGN KEY (`sku_id`) REFERENCES `tb_item`(`sku_id`),
  INDEX `idx_kartu_sku_tgl` (`sku_id`, `tanggal`, `kartu_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 10. Subsistem Pembelian (Header PO / Faktur / LPB)
CREATE TABLE `tb_pembelian` (
  `trx_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_po` VARCHAR(40) NOT NULL UNIQUE,
  `no_faktur` VARCHAR(40) NULL,
  `no_lpb` VARCHAR(40) NULL,
  `periode_id` INT NOT NULL,
  `partner_id` INT NULL,
  `tanggal` DATE NOT NULL,
  `jatuh_tempo` DATE NULL,
  `termin` VARCHAR(30) NOT NULL,
  `jenis_beli` ENUM('KREDIT','TUNAI','ASET','OVERHAUL','PENDIRIAN','KAS_KECIL') NOT NULL DEFAULT 'KREDIT',
  `status_dok` ENUM('TERBUKA','DITERIMA','DIBAYAR') NOT NULL DEFAULT 'TERBUKA',
  `subtotal` BIGINT NOT NULL DEFAULT 0,
  `retur_total` BIGINT NOT NULL DEFAULT 0,
  `diskon_didapat` BIGINT NOT NULL DEFAULT 0,
  `denda_dibayar` BIGINT NOT NULL DEFAULT 0,
  `total_neto` BIGINT NOT NULL DEFAULT 0,
  `sisa_utang` BIGINT NOT NULL DEFAULT 0,
  `keterangan` VARCHAR(255) NULL,
  `is_historical` TINYINT(1) NOT NULL DEFAULT 0,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_beli_periode` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`),
  CONSTRAINT `fk_beli_vendor` FOREIGN KEY (`partner_id`) REFERENCES `tb_vendor`(`vendor_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 11. Subsistem Pembelian Detail
CREATE TABLE `tb_pembelian_detail` (
  `detail_id` INT AUTO_INCREMENT PRIMARY KEY,
  `trx_id` INT NOT NULL,
  `sku_id` INT NULL,
  `kode_akun_tujuan` VARCHAR(20) NOT NULL,
  `deskripsi` VARCHAR(200) NOT NULL,
  `qty` INT NOT NULL DEFAULT 1,
  `harga_satuan` BIGINT NOT NULL DEFAULT 0,
  `subtotal` BIGINT NOT NULL DEFAULT 0,
  `batch_seri` VARCHAR(60) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_belidet_trx` FOREIGN KEY (`trx_id`) REFERENCES `tb_pembelian`(`trx_id`) ON DELETE CASCADE,
  CONSTRAINT `fk_belidet_sku` FOREIGN KEY (`sku_id`) REFERENCES `tb_item`(`sku_id`),
  CONSTRAINT `fk_belidet_akun` FOREIGN KEY (`kode_akun_tujuan`) REFERENCES `tb_akun`(`kode_akun`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 12. Subsistem Penjualan (Header SO / Faktur / SJ)
CREATE TABLE `tb_penjualan` (
  `trx_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_so` VARCHAR(40) NOT NULL UNIQUE,
  `no_faktur` VARCHAR(40) NULL,
  `no_sj` VARCHAR(40) NULL,
  `periode_id` INT NOT NULL,
  `partner_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `jatuh_tempo` DATE NULL,
  `termin` VARCHAR(30) NOT NULL,
  `jenis_jual` ENUM('TUNAI','KREDIT') NOT NULL DEFAULT 'KREDIT',
  `status_dok` ENUM('DIPESAN','TERKIRIM','PARSIAL','LUNAS') NOT NULL DEFAULT 'DIPESAN',
  `subtotal` BIGINT NOT NULL DEFAULT 0,
  `retur_total` BIGINT NOT NULL DEFAULT 0,
  `diskon_diberikan` BIGINT NOT NULL DEFAULT 0,
  `denda_diterima` BIGINT NOT NULL DEFAULT 0,
  `total_neto` BIGINT NOT NULL DEFAULT 0,
  `sisa_piutang` BIGINT NOT NULL DEFAULT 0,
  `keterangan` VARCHAR(255) NULL,
  `is_historical` TINYINT(1) NOT NULL DEFAULT 0,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_jual_periode` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`),
  CONSTRAINT `fk_jual_customer` FOREIGN KEY (`partner_id`) REFERENCES `tb_customer`(`customer_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 13. Subsistem Penjualan Detail
CREATE TABLE `tb_penjualan_detail` (
  `detail_id` INT AUTO_INCREMENT PRIMARY KEY,
  `trx_id` INT NOT NULL,
  `sku_id` INT NULL,
  `kode_akun_persediaan` VARCHAR(20) NULL,
  `deskripsi` VARCHAR(200) NOT NULL,
  `qty` INT NOT NULL DEFAULT 1,
  `harga_jual` BIGINT NOT NULL DEFAULT 0,
  `subtotal` BIGINT NOT NULL DEFAULT 0,
  `hpp_total` BIGINT NOT NULL DEFAULT 0,
  `batch_seri` VARCHAR(60) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_jualdet_trx` FOREIGN KEY (`trx_id`) REFERENCES `tb_penjualan`(`trx_id`) ON DELETE CASCADE,
  CONSTRAINT `fk_jualdet_sku` FOREIGN KEY (`sku_id`) REFERENCES `tb_item`(`sku_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 14. Jejak Kalkulasi HPP
CREATE TABLE `tb_hpp` (
  `hpp_id` INT AUTO_INCREMENT PRIMARY KEY,
  `penjualan_id` INT NOT NULL,
  `penjualan_detail_id` INT NULL,
  `sku_id` INT NULL,
  `metode` VARCHAR(30) NOT NULL,
  `qty` INT NOT NULL DEFAULT 0,
  `hpp_satuan` BIGINT NOT NULL DEFAULT 0,
  `hpp_total` BIGINT NOT NULL DEFAULT 0,
  `layer_info` TEXT NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_hpp_jual` FOREIGN KEY (`penjualan_id`) REFERENCES `tb_penjualan`(`trx_id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 15. Retur Pembelian (MD) & Retur Penjualan (MK)
CREATE TABLE `tb_retur` (
  `retur_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_bukti` VARCHAR(40) NOT NULL UNIQUE,
  `jenis_retur` ENUM('BELI','JUAL') NOT NULL,
  `ref_trx_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `partner_id` INT NOT NULL,
  `sku_id` INT NULL,
  `qty` INT NOT NULL DEFAULT 0,
  `nilai_retur` BIGINT NOT NULL DEFAULT 0,
  `nilai_hpp` BIGINT NOT NULL DEFAULT 0,
  `alasan` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 16. Pelunasan Utang (BKK) & Pelunasan Piutang (BKM)
CREATE TABLE `tb_pelunasan` (
  `pelunasan_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_bukti` VARCHAR(40) NOT NULL,
  `jenis` ENUM('UTANG','PIUTANG') NOT NULL,
  `ref_trx_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `pokok_bayar` BIGINT NOT NULL DEFAULT 0,
  `diskon` BIGINT NOT NULL DEFAULT 0,
  `denda` BIGINT NOT NULL DEFAULT 0,
  `kas_total` BIGINT NOT NULL DEFAULT 0,
  `keterangan` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 17. Aset Tetap, SDA & Tak Berwujud
CREATE TABLE `tb_aset_tetap` (
  `aset_id` INT AUTO_INCREMENT PRIMARY KEY,
  `kode_aset` VARCHAR(20) NOT NULL UNIQUE,
  `nama_aset` VARCHAR(120) NOT NULL,
  `kelompok` ENUM('TANAH','GEDUNG','PERALATAN','KENDARAAN','SDA','MEREK') NOT NULL,
  `kode_akun_aset` VARCHAR(20) NOT NULL,
  `kode_akun_akum` VARCHAR(20) NULL,
  `tgl_perolehan` DATE NOT NULL,
  `harga_perolehan` BIGINT NOT NULL,
  `nilai_residu` BIGINT NOT NULL DEFAULT 0,
  `masa_manfaat_tahun` INT NOT NULL DEFAULT 0,
  `kapasitas_total` BIGINT NOT NULL DEFAULT 0,
  `metode_penyusutan` ENUM('TIDAK_DISUSUTKAN','GARIS_LURUS','JAM_PEMAKAIAN','SALDO_MENURUN_GANDA','UNIT_PRODUKSI','AMORTISASI_GL') NOT NULL,
  `akumulasi_tercatat` BIGINT NOT NULL DEFAULT 0,
  `status_aset` ENUM('AKTIF','DIHENTIKAN') NOT NULL DEFAULT 'AKTIF',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_aset_akun` FOREIGN KEY (`kode_akun_aset`) REFERENCES `tb_akun`(`kode_akun`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 18. Kas Kecil Imprest (Rp 5.000.000)
CREATE TABLE `tb_kas_kecil` (
  `kas_kecil_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_bukti` VARCHAR(40) NOT NULL,
  `tanggal` DATE NOT NULL,
  `jenis` ENUM('PEMBENTUKAN','PENGELUARAN','PENGISIAN_KEMBALI') NOT NULL,
  `kode_akun_beban` VARCHAR(20) NULL,
  `nominal` BIGINT NOT NULL,
  `keterangan` VARCHAR(255) NULL,
  `status_isi_ulang` ENUM('TERBUKA','DIISI_ULANG') NOT NULL DEFAULT 'TERBUKA',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 19. Produksi, Reparasi & Bordir (SPK & SPB)
CREATE TABLE `tb_produksi_reparasi` (
  `prod_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_spk` VARCHAR(40) NOT NULL,
  `no_spb` VARCHAR(40) NULL,
  `tanggal` DATE NOT NULL,
  `jenis` ENUM('SPK_JASA','SPB_BAHAN') NOT NULL,
  `nama_pelanggan` VARCHAR(120) NULL,
  `deskripsi` VARCHAR(255) NOT NULL,
  `nilai_jasa` BIGINT NOT NULL DEFAULT 0,
  `nilai_bahan` BIGINT NOT NULL DEFAULT 0,
  `status_spk` ENUM('PROSES','SELESAI') NOT NULL DEFAULT 'PROSES',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 20. Stock Opname (Prefix OPN-)
CREATE TABLE `tb_stock_opname` (
  `opname_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_opname` VARCHAR(40) NOT NULL UNIQUE,
  `tanggal` DATE NOT NULL,
  `sku_id` INT NULL,
  `kode_akun_persediaan` VARCHAR(20) NOT NULL,
  `qty_sistem` INT NOT NULL DEFAULT 0,
  `qty_fisik` INT NOT NULL DEFAULT 0,
  `selisih_qty` INT NOT NULL DEFAULT 0,
  `selisih_nilai` BIGINT NOT NULL DEFAULT 0,
  `status_opname` ENUM('DRAFT','APPROVED') NOT NULL DEFAULT 'DRAFT',
  `approved_by` VARCHAR(50) NULL,
  `keterangan` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 21. Master Karyawan (Perajin & Staf)
CREATE TABLE `tb_karyawan` (
  `karyawan_id` INT AUTO_INCREMENT PRIMARY KEY,
  `nik` VARCHAR(20) NOT NULL UNIQUE,
  `nama` VARCHAR(100) NOT NULL,
  `jabatan` VARCHAR(80) NOT NULL,
  `tipe` ENUM('PERAJIN','STAF') NOT NULL,
  `tarif_jam` BIGINT NOT NULL DEFAULT 0,
  `gaji_tetap` BIGINT NOT NULL DEFAULT 0,
  `is_active` TINYINT(1) NOT NULL DEFAULT 1,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 22. Absensi & Kartu Jam Kerja
CREATE TABLE `tb_absensi_jam_kerja` (
  `absensi_id` INT AUTO_INCREMENT PRIMARY KEY,
  `karyawan_id` INT NOT NULL,
  `periode_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `jam_kerja` DECIMAL(6,2) NOT NULL DEFAULT 0,
  `hari_hadir` INT NOT NULL DEFAULT 0,
  `upah_dihitung` BIGINT NOT NULL DEFAULT 0,
  `keterangan` VARCHAR(200) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_abs_kar` FOREIGN KEY (`karyawan_id`) REFERENCES `tb_karyawan`(`karyawan_id`),
  CONSTRAINT `fk_abs_per` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 23. Penggajian (Tunai, Akrual, Pelunasan)
CREATE TABLE `tb_penggajian` (
  `gaji_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_bukti` VARCHAR(40) NOT NULL,
  `periode_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `jenis_proses` ENUM('TUNAI','AKRUAL','PELUNASAN') NOT NULL,
  `total_upah_perajin` BIGINT NOT NULL DEFAULT 0,
  `total_gaji_staf` BIGINT NOT NULL DEFAULT 0,
  `total_beban` BIGINT NOT NULL DEFAULT 0,
  `keterangan` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_gaji_per` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 24. Utang Gaji & Upah (2.1.2.01)
CREATE TABLE `tb_utang_gaji` (
  `utang_gaji_id` INT AUTO_INCREMENT PRIMARY KEY,
  `gaji_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `nominal_awal` BIGINT NOT NULL,
  `sisa_utang` BIGINT NOT NULL,
  `status_lunas` ENUM('TERBUKA','LUNAS') NOT NULL DEFAULT 'TERBUKA',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_ug_gaji` FOREIGN KEY (`gaji_id`) REFERENCES `tb_penggajian`(`gaji_id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 25. Pendanaan & Ekuitas
CREATE TABLE `tb_ekuitas` (
  `ekuitas_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_bukti` VARCHAR(40) NOT NULL,
  `tanggal` DATE NOT NULL,
  `jenis` ENUM('MODAL_AWAL','SAHAM_TAMBAHAN','DIVIDEN','OBLIGASI_TERBIT','OBLIGASI_LUNAS') NOT NULL,
  `nominal` BIGINT NOT NULL,
  `keterangan` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 26. Mapping Kode Akun Otomatis (Mencakup SEMUA event sistem)
CREATE TABLE `tb_mapping_akun` (
  `map_id` INT AUTO_INCREMENT PRIMARY KEY,
  `kode_event` VARCHAR(50) NOT NULL UNIQUE,
  `nama_event` VARCHAR(120) NOT NULL,
  `akun_debit` VARCHAR(255) NOT NULL,
  `akun_kredit` VARCHAR(255) NOT NULL,
  `kondisi` VARCHAR(255) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 27. Jurnal Umum Header (Enforced DR == CR)
CREATE TABLE `tb_jurnal_umum` (
  `jurnal_id` INT AUTO_INCREMENT PRIMARY KEY,
  `periode_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `no_bukti` VARCHAR(40) NOT NULL,
  `kode_event` VARCHAR(50) NOT NULL,
  `sumber` VARCHAR(40) NOT NULL,
  `ref_id` INT NULL,
  `keterangan` VARCHAR(255) NOT NULL,
  `total_debit` BIGINT NOT NULL DEFAULT 0,
  `total_kredit` BIGINT NOT NULL DEFAULT 0,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_jurnal_periode` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`),
  CONSTRAINT `chk_jurnal_seimbang` CHECK (`total_debit` = `total_kredit` AND `total_debit` > 0),
  INDEX `idx_jurnal_tgl` (`tanggal`),
  INDEX `idx_jurnal_bukti` (`no_bukti`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 28. Jurnal Detail (Baris Debit & Kredit)
CREATE TABLE `tb_jurnal_detail` (
  `detail_id` INT AUTO_INCREMENT PRIMARY KEY,
  `jurnal_id` INT NOT NULL,
  `kode_akun` VARCHAR(20) NOT NULL,
  `debit` BIGINT NOT NULL DEFAULT 0,
  `kredit` BIGINT NOT NULL DEFAULT 0,
  `uraian` VARCHAR(200) NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_jdet_jurnal` FOREIGN KEY (`jurnal_id`) REFERENCES `tb_jurnal_umum`(`jurnal_id`) ON DELETE CASCADE,
  CONSTRAINT `fk_jdet_akun` FOREIGN KEY (`kode_akun`) REFERENCES `tb_akun`(`kode_akun`),
  CONSTRAINT `chk_jdet_nonneg` CHECK (`debit` >= 0 AND `kredit` >= 0 AND (`debit` > 0 OR `kredit` > 0)),
  INDEX `idx_jdet_akun` (`kode_akun`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 29. Jurnal Penyesuaian (AJP)
CREATE TABLE `tb_jurnal_penyesuaian` (
  `ajp_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_bukti` VARCHAR(40) NOT NULL,
  `periode_id` INT NOT NULL,
  `tanggal` DATE NOT NULL,
  `kode_ajp` VARCHAR(40) NOT NULL,
  `jurnal_id` INT NOT NULL,
  `parameter_json` TEXT NULL,
  `keterangan` VARCHAR(255) NOT NULL,
  `is_asumsi` TINYINT(1) NOT NULL DEFAULT 0,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_ajp_periode` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`),
  CONSTRAINT `fk_ajp_jurnal` FOREIGN KEY (`jurnal_id`) REFERENCES `tb_jurnal_umum`(`jurnal_id`) ON DELETE CASCADE
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 30. Draft SPP (Notifikasi ROP)
CREATE TABLE `tb_spp_draft` (
  `spp_id` INT AUTO_INCREMENT PRIMARY KEY,
  `no_spp` VARCHAR(40) NOT NULL UNIQUE,
  `sku_id` INT NOT NULL,
  `stok_saat_ini` INT NOT NULL,
  `rop` INT NOT NULL,
  `qty_rekomendasi` INT NOT NULL,
  `status_spp` ENUM('DRAFT','DIPROSES','SELESAI') NOT NULL DEFAULT 'DRAFT',
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_spp_sku` FOREIGN KEY (`sku_id`) REFERENCES `tb_item`(`sku_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 31. Parameter Akhir Periode & Kebijakan Konfigurabel
CREATE TABLE `tb_parameter_periode` (
  `param_id` INT AUTO_INCREMENT PRIMARY KEY,
  `periode_id` INT NOT NULL UNIQUE,
  `jam_mesin_pakai` INT NOT NULL DEFAULT 600,
  `dasar_penyusutan_mesin` BIGINT NOT NULL DEFAULT 60000000,
  `sda_kg_realisasi` INT NOT NULL DEFAULT 1000,
  `reklasifikasi_utang_bank` BIGINT NOT NULL DEFAULT 40000000,
  `diskon_tunai_p16_18_aktif` TINYINT(1) NOT NULL DEFAULT 0,
  `updated_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `updated_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP ON UPDATE CURRENT_TIMESTAMP,
  CONSTRAINT `fk_param_periode` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 32. Arsip Laporan Keuangan
CREATE TABLE `tb_arsip_laporan` (
  `arsip_id` INT AUTO_INCREMENT PRIMARY KEY,
  `periode_id` INT NOT NULL,
  `jenis_laporan` VARCHAR(60) NOT NULL,
  `tanggal_generate` DATETIME NOT NULL DEFAULT CURRENT_TIMESTAMP,
  `snapshot_json` LONGTEXT NOT NULL,
  `created_by` VARCHAR(50) NOT NULL DEFAULT 'SYSTEM',
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  CONSTRAINT `fk_arsip_periode` FOREIGN KEY (`periode_id`) REFERENCES `tb_periode`(`periode_id`)
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 33. Log Error Transaksi & Rollback
CREATE TABLE `tb_log_error` (
  `log_id` INT AUTO_INCREMENT PRIMARY KEY,
  `modul` VARCHAR(60) NOT NULL,
  `pesan_error` VARCHAR(255) NOT NULL,
  `detail_json` TEXT NULL,
  `user_id` INT NULL,
  `created_at` TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP
) ENGINE=InnoDB DEFAULT CHARSET=utf8mb4 COLLATE=utf8mb4_unicode_ci;

-- 34. Buku Besar (VIEW konsisten dari tb_jurnal_umum & tb_jurnal_detail)
CREATE VIEW `tb_buku_besar` AS
SELECT
  jd.`detail_id`,
  ju.`jurnal_id`,
  ju.`periode_id`,
  ju.`tanggal`,
  ju.`no_bukti`,
  ju.`kode_event`,
  ju.`sumber`,
  ju.`keterangan`,
  jd.`kode_akun`,
  a.`nama_akun`,
  a.`kategori`,
  a.`saldo_normal`,
  jd.`debit`,
  jd.`kredit`,
  jd.`uraian`,
  ju.`created_by`
FROM `tb_jurnal_detail` jd
JOIN `tb_jurnal_umum` ju ON jd.`jurnal_id` = ju.`jurnal_id`
JOIN `tb_akun` a ON jd.`kode_akun` = a.`kode_akun`
ORDER BY jd.`kode_akun`, ju.`tanggal`, ju.`jurnal_id`, jd.`detail_id`;

