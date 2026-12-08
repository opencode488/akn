# Sistem Informasi Akuntansi EMKM — PT. Semesta Berbicara (Windows 10/11)

Aplikasi web **Sistem Informasi Akuntansi (SAK EMKM)** untuk **PT. Semesta Berbicara** (usaha dagang sepatu, sandal, peralatan sekolah + jasa reparasi sepatu & bordir; Surakarta), periode akuntansi **01 September – 30 November 2026**, basis akrual, mata uang Rupiah, Non-PKP (tanpa PPN).

Aplikasi berjalan **100% lokal** dalam satu server C++ (`http://localhost:8080`) yang melayani REST API sekaligus tampilan web React.

---

## Yang Dibutuhkan di Windows 10 / 11

Sebelum menjalankan aplikasi dari source code di Windows 10/11 (64-bit), siapkan perangkat lunak berikut:

1. **XAMPP for Windows** ([apachefriends.org](https://www.apachefriends.org/))
   - Menyediakan **MySQL / MariaDB** (port `3306`), **Apache**, dan **phpMyAdmin**.
2. **Visual Studio 2022** (Community / Build Tools) ([visualstudio.microsoft.com](https://visualstudio.microsoft.com/))
   - Saat instalasi, centang workload **"Desktop development with C++"** (MSVC compiler + Windows SDK).
3. **CMake** versi 3.16+ ([cmake.org](https://cmake.org/download/))
   - Saat instalasi, pilih **"Add CMake to the system PATH for all users"**.
4. **Git for Windows** ([git-scm.com](https://git-scm.com/))
   - Dibutuhkan untuk meng-clone `vcpkg`.
5. **vcpkg** (C++ package manager untuk dependensi `drogon[mysql]`, `jsoncpp`, `openssl`, `gtest`).
6. **Node.js LTS** (v20 / v22+) ([nodejs.org](https://nodejs.org/))
   - **Hanya dipakai saat build frontend** (`npm install && npm run build`). Saat aplikasi dijalankan, Node.js tidak dibutuhkan lagi.

---

## Panduan Instalasi & Menjalankan di Windows 10 / 11

### 1. Instal XAMPP & Impor Database di phpMyAdmin

1. Buka **XAMPP Control Panel**, klik **Start** pada **Apache** dan **MySQL** (pastikan MySQL berjalan di port `3306`).
2. Buka browser dan akses **`http://localhost/phpmyadmin`**.
3. Klik tab **Import**:
   - Pilih file **`database\schema.sql`** lalu klik **Import / Go** di bagian bawah. (Ini akan membuat database `semesta_berbicara`, 33 tabel `InnoDB` `utf8mb4`, dan view `tb_buku_besar`).
4. Klik nama database **`semesta_berbicara`** di panel kiri phpMyAdmin, klik tab **Import** lagi:
   - Pilih file **`database\seed.sql`** lalu klik **Import / Go**. (Mengisi 49 Bagan Akun, 20 Vendor, 20 Customer, 20 SKU, 8 Karyawan, 6 User RBAC, dan 38 Mapping Akun Event).

### 2. Siapkan File Konfigurasi `config.json`

Buka **PowerShell** di folder root proyek, lalu salin template konfigurasi:

```powershell
Copy-Item config.json.example config.json
```

Pastikan isi `config.json` sesuai dengan pengaturan MySQL XAMPP (default XAMPP tanpa password):
```json
{
  "db": {
    "host": "127.0.0.1",
    "port": 3306,
    "user": "root",
    "password": "",
    "database": "semesta_berbicara",
    "connection_number": 4
  },
  "server": {
    "host": "0.0.0.0",
    "port": 8080,
    "static_dir": "./frontend/dist",
    "threads": 4
  }
}
```

### 3. Build Frontend (React + Vite)

Di **PowerShell** (dari folder root proyek):

```powershell
cd frontend
npm install
npm run build
cd ..
```

Folder hasil build akan terbentuk di `frontend\dist`.

### 4. Pasang Library C++ via `vcpkg` & Build Backend

Buka **PowerShell** (atau **Developer PowerShell for VS 2022**):

```powershell
# A. Pasang vcpkg & library C++ (hanya dilakukan 1 kali per komputer)
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat
C:\vcpkg\vcpkg install drogon[mysql]:x64-windows jsoncpp:x64-windows openssl:x64-windows gtest:x64-windows

# B. Configure & Build Backend C++
cmake -S backend -B backend/build -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build backend/build --config Release

# C. Jalankan Unit Test GoogleTest (verifikasi engine akuntansi)
ctest --test-dir backend/build -C Release --output-on-failure
```

*(Catatan: Jika `vcpkg` mengeluarkan `.dll` di `backend\build\Release`, CMake/vcpkg akan menyalinnya otomatis saat build Release).*

### 5. Muat Data Awal 56 Kejadian Kronologi & Jalankan Server

1. Pastikan **MySQL XAMPP** sedang berjalan, lalu muat 56 kejadian kronologi (+ asumsi `U-16`) beserta layer stok awal demo:
   ```powershell
   .\backend\build\Release\semesta_server.exe --seed-kronologi
   ```
   *(Atau bisa juga dimuat dari antarmuka web melalui menu **Pengaturan** setelah login sebagai `acc`).*

2. Jalankan server aplikasi:
   ```powershell
   .\backend\build\Release\semesta_server.exe
   ```

3. Buka browser (Chrome / Edge) dan akses:
   **`http://localhost:8080`**

---

## Akun Demo RBAC

Password untuk seluruh akun demo: **`password123`**

| Username | Role | Nama | Hak Akses Utama |
|---|---|---|---|
| `purch` | `ROLE_PURCH` | Rina Wijaya | Buat PO, pembelian tunai, kartu utang, pantau ROP |
| `sales` | `ROLE_SALES` | Budi Santoso | Buat Sales Order kredit, retur jual, buat SPK |
| `wh` | `ROLE_WH` | Sari Kusuma | Approve LPB, Approve Surat Jalan, SPK/SPB, input Stock Opname (`OPN-`) |
| `cashier` | `ROLE_CASHIER` | Andi Pratama | Cash Sales, BKM pelunasan piutang, BKK pelunasan utang, Kas Kecil |
| `acc` | `ROLE_ACC` | Dina Hartati | Audit, approve hapus piutang & opname, pendanaan, AJP, closing, laporan SAK EMKM |
| `hr` | `ROLE_HR` | Dewi Lestari | Input kartu jam kerja perajin & presensi staf, hitung & proses payroll |

---

## Pemecahan Masalah Umum di Windows

- **Error koneksi MySQL / `Can't connect to MySQL server`:** Pastikan MySQL di XAMPP Control Panel sudah berstatus **Running** (hijau) pada port `3306` dan `config.json` memakai `"host": "127.0.0.1"`.
- **Port `8080` sudah terpakai aplikasi lain:** Ubah `"port": 8080` pada `config.json` (mis. menjadi `8081`), lalu akses `http://localhost:8081`.
- **Tampilan web masih versi lama setelah update:** Lakukan hard refresh di browser dengan **`Ctrl + Shift + R`**.
- **Alternatif Windows dengan Docker / WSL2:** Jika tidak ingin memasang Visual Studio & vcpkg di Windows, aktifkan **WSL2 (Ubuntu)** di Windows 10/11, pasang `build-essential cmake ninja-build libdrogon-dev libjsoncpp-dev libmariadb-dev libssl-dev uuid-dev libgtest-dev`, arahkan `host` di `config.json` ke IP host Windows tempat XAMPP berjalan (atau jalankan MariaDB di WSL), lalu build & jalankan dari terminal WSL2.
