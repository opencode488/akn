# Catatan Asumsi Implementasi

Dokumen ini merangkum asumsi akuntansi dan teknis yang diambil selama pembangunan Sistem Informasi Akuntansi PT. Semesta Berbicara agar konsisten antara kronologi, engine C++, dan laporan keuangan SAK EMKM:

1. **Asumsi Reklasifikasi Utang Bank (`AJP-004`):**
   Pinjaman investasi bank sebesar Rp 200.000.000 diasumsikan memiliki tenor angsuran pokok 5 tahun merata (Rp 40.000.000/tahun). Bagian yang jatuh tempo kurang dari 1 tahun sebesar **Rp 40.000.000** direklasifikasi dari `2.2.1.01 Utang Bank` ke `2.1.3.01 Utang Jangka Pendek (Bagian Lancar Utang Bank)`. Nilai ini dikonfigurasi di tabel `tb_parameter_periode` dan dapat diubah oleh `ROLE_ACC`.

2. **Asumsi Penghentian Mesin Lama (`U-16` / `AJP-005`):**
   Laporan PDF mencantumkan `AJP-005` penghentian mesin lama (harga perolehan Rp 2.000.000, akumulasi Rp 500.000, rugi Rp 1.500.000) tanpa entri pada tabel kronologi Bab III. Aplikasi mencatatnya sebagai kejadian **U-16** tanggal 30 November 2026 dengan penanda `is_asumsi = 1`.

3. **Dasar Penyusutan Mesin Setelah Overhaul (`U-10`):**
   Overhaul mesin tanggal 10 Oktober 2026 sebesar Rp 12.000.000 dikapitalisasi ke akun `1.2.1.04` (sehingga saldo kotor sebelum U-16 menjadi Rp 72.000.000, dan setelah U-16 menjadi Rp 70.000.000). Sesuai ketetapan Bab 10.7, penyusutan metode jam pemakaian (600 / 10.000 jam, residu Rp 10.000.000) secara default memakai dasar **Rp 60.000.000** sehingga beban depresiasi mesin = **Rp 3.000.000**. Parameter `dasar_penyusutan_mesin` di menu **Pengaturan** dapat diubah menjadi **Rp 72.000.000** (yang akan menghasilkan Rp 3.720.000).

4. **Pembelian Tunai Seketika pada Vendor Termin 2/10 (`P-16` s.d. `P-18`):**
   Sesuai ketetapan Bab 10.8, pembelian yang dibayar tunai seketika pada vendor dengan termin standar `2/10,n/30` **tidak** mendapat diskon 2% secara default (`diskon_tunai_p16_18_aktif = 0`). Antarmuka menampilkan peringatan kebijakan ketika transaksi serupa diinput, dan `ROLE_ACC` dapat mengaktifkan opsi diskon melalui menu **Pengaturan**.

5. **Denda Keterlambatan Utang Dagang:**
   Sesuai laporan, tidak ada akrual denda otomatis untuk faktur utang dagang yang masih terbuka per 30 November 2026. Denda keterlambatan pemasok hanya dicatat saat pelunasan terlambat dilakukan dengan input manual nominal sesuai kontrak vendor (contoh: P-10 ke V-08 sebesar Rp 400.000).

6. **Mode "Impor Laporan" untuk 56 Kejadian Historis & Layer Stok Awal Demo:**
   Karena tabel kronologi pada PDF tidak merinci kuantitas (qty) dan harga per SKU pada setiap faktur gabungan (mis. J-03, J-05, J-15..J-20), 56 kejadian historis dimuat menggunakan *mode impor laporan* (nilai nominal dan HPP mengikuti kronologi). Agar aplikasi demo tetap dapat melakukan transaksi baru (SO Arrival, Cash Sales, Retur, Opname) dengan algoritma **Selective Costing**, **FIFO**, dan **Moving Average** sungguhan, sistem menyemai layer stok awal demo pada `tb_stok_layer` dengan total nilai akhir persis sama dengan saldo 30 November 2026:
   - `1.1.3.01` (Selective): Rp 34.300.000
   - `1.1.3.02` (FIFO, termasuk multi-layer pada SKU-06, SKU-07, SKU-12 dan stok `SKU-10` = 45 ≤ ROP 50): Rp 32.100.000
   - `1.1.3.03` (Moving Average): Rp 17.400.000

7. **Alokasi HPP Gabungan & Rincian SPK:**
   - Pada `J-05` (HPP Rp 14.500.000) dan `J-06` (HPP Rp 13.500.000), alokasi ke `1.1.3.02` = Rp 23.000.000 (J-04 Rp 14 jt + J-05 Rp 9 jt) dan ke `1.1.3.03` = Rp 19.000.000 (J-05 Rp 5,5 jt + J-06 Rp 13,5 jt).
   - Pada `J-15..J-20` (total HPP Rp 52.000.000), alokasi ke `1.1.3.02` = Rp 30.000.000 (J-15 Rp 7,5 jt + J-18 Rp 11,5 jt + J-19 Rp 9,5 jt + J-20 Rp 1,5 jt) dan ke `1.1.3.03` = Rp 22.000.000 (J-16 Rp 7,2 jt + J-17 Rp 7,3 jt + J-20 Rp 7,5 jt).
   - 15 SPK jasa reparasi & bordir (`SPK-01` s.d. `SPK-15`) dirinci menjadi 5 SPK × Rp 2.000.000 + 10 SPK × Rp 1.500.000 = Rp 25.000.000.

8. **Lingkup Pajak & Kas Kecil:**
   PT. Semesta Berbicara berstatus Non-PKP (tanpa PPN) dan PPh Final UMKM tidak diperhitungkan pada periode ini. Pengisian kembali Kas Kecil Imprest Rp 5.000.000 dilakukan melalui BKK setelah pertanggungjawaban pengeluaran (≤ Rp 750.000/transaksi).

