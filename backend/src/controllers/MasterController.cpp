#include "controllers/MasterController.hpp"
#include "engine/AccountingEngine.hpp"
#include "engine/DbJournalService.hpp"

#include <map>

namespace semesta::controllers {

using service::DbJournalService;
using engine::AccountingEngine;

void MasterController::dashboard(const drogon::HttpRequestPtr& req,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) {
        cb(errResp);
        return;
    }

    auto periode = DbJournalService::getActivePeriode(db);

    // Hitung saldo akun kunci dari tb_jurnal_detail
    auto saldoRes = db->execSqlSync(
        "SELECT a.kode_akun, a.saldo_normal, "
        "COALESCE(SUM(jd.debit), 0) AS sum_dr, COALESCE(SUM(jd.kredit), 0) AS sum_cr "
        "FROM tb_akun a "
        "LEFT JOIN tb_jurnal_detail jd ON a.kode_akun = jd.kode_akun "
        "LEFT JOIN tb_jurnal_umum ju ON jd.jurnal_id = ju.jurnal_id AND ju.periode_id = ? "
        "GROUP BY a.kode_akun, a.saldo_normal",
        periode.periode_id
    );

    std::map<std::string, int64_t> netBal;
    for (const auto& row : saldoRes) {
        std::string kode = row["kode_akun"].as<std::string>();
        std::string norm = row["saldo_normal"].as<std::string>();
        int64_t dr = row["sum_dr"].as<int64_t>();
        int64_t cr = row["sum_cr"].as<int64_t>();
        netBal[kode] = (norm == "K") ? (cr - dr) : (dr - cr);
    }

    int64_t kasTotal = netBal["1.1.1.01"] + netBal["1.1.1.02"];
    int64_t piutangBruto = netBal["1.1.2.01"];
    int64_t cadanganPiutang = netBal["1.1.2.02"];
    int64_t piutangNeto = piutangBruto - cadanganPiutang;
    int64_t utangDagang = netBal["2.1.1.01"];
    int64_t persediaanTotal = netBal["1.1.3.01"] + netBal["1.1.3.02"] + netBal["1.1.3.03"];

    int64_t pendBersih = netBal["4.1.1.01"] + netBal["4.1.2.01"] - netBal["4.1.3.01"] - netBal["4.1.3.02"];
    int64_t bebanUsaha = netBal["5.1.1.01"] + netBal["5.1.3.01"] +
                         netBal["6.1.1.01"] + netBal["6.1.2.01"] + netBal["6.1.2.02"] +
                         netBal["6.1.3.01"] + netBal["6.1.4.01"] + netBal["6.1.5.01"] +
                         netBal["6.1.6.01"] + netBal["6.1.7.01"] + netBal["6.1.7.02"] + netBal["6.1.7.03"];
    int64_t pendLain = netBal["4.2.1.01"];
    int64_t bebanLain = netBal["6.2.1.01"] + netBal["6.2.2.01"] + netBal["6.2.3.01"];
    int64_t labaBersih = pendBersih - bebanUsaha + pendLain - bebanLain;

    // Grafik arus kas harian
    auto kasHarianRes = db->execSqlSync(
        "SELECT CAST(ju.tanggal AS CHAR) AS tgl, "
        "COALESCE(SUM(jd.debit), 0) AS kas_masuk, COALESCE(SUM(jd.kredit), 0) AS kas_keluar "
        "FROM tb_jurnal_detail jd "
        "JOIN tb_jurnal_umum ju ON jd.jurnal_id = ju.jurnal_id "
        "WHERE ju.periode_id = ? AND jd.kode_akun = '1.1.1.01' "
        "GROUP BY ju.tanggal ORDER BY ju.tanggal ASC",
        periode.periode_id
    );
    Json::Value kasChart(Json::arrayValue);
    int64_t runningKas = 0;
    for (const auto& r : kasHarianRes) {
        int64_t in = r["kas_masuk"].as<int64_t>();
        int64_t out = r["kas_keluar"].as<int64_t>();
        runningKas += (in - out);
        Json::Value pt;
        pt["tanggal"] = r["tgl"].as<std::string>();
        pt["masuk"] = static_cast<Json::Int64>(in);
        pt["keluar"] = static_cast<Json::Int64>(out);
        pt["saldo"] = static_cast<Json::Int64>(runningKas);
        kasChart.append(pt);
    }

    // Grafik penjualan vs HPP per bulan
    auto salesChartRes = db->execSqlSync(
        "SELECT DATE_FORMAT(ju.tanggal, '%Y-%m') AS bulan, "
        "COALESCE(SUM(CASE WHEN jd.kode_akun IN ('4.1.1.01','4.1.2.01') THEN jd.kredit - jd.debit ELSE 0 END), 0) AS penjualan, "
        "COALESCE(SUM(CASE WHEN jd.kode_akun = '5.1.1.01' THEN jd.debit - jd.kredit ELSE 0 END), 0) AS hpp "
        "FROM tb_jurnal_detail jd "
        "JOIN tb_jurnal_umum ju ON jd.jurnal_id = ju.jurnal_id "
        "WHERE ju.periode_id = ? "
        "GROUP BY DATE_FORMAT(ju.tanggal, '%Y-%m') ORDER BY bulan ASC",
        periode.periode_id
    );
    Json::Value salesChart(Json::arrayValue);
    for (const auto& r : salesChartRes) {
        Json::Value pt;
        pt["bulan"] = r["bulan"].as<std::string>();
        pt["penjualan"] = static_cast<Json::Int64>(r["penjualan"].as<int64_t>());
        pt["hpp"] = static_cast<Json::Int64>(r["hpp"].as<int64_t>());
        salesChart.append(pt);
    }

    // Aging Piutang terbuka per tanggal akhir periode (2026-11-30)
    auto openArRes = db->execSqlSync(
        "SELECT p.trx_id, p.no_faktur, c.kode_customer, c.nama_customer, "
        "CAST(p.tanggal AS CHAR) AS tgl, CAST(p.jatuh_tempo AS CHAR) AS jt, p.sisa_piutang, p.termin "
        "FROM tb_penjualan p "
        "JOIN tb_customer c ON p.partner_id = c.customer_id "
        "WHERE p.sisa_piutang > 0 AND p.status_dok IN ('TERKIRIM', 'PARSIAL')"
    );
    std::vector<engine::OpenInvoice> openInvoices;
    Json::Value overdueAlerts(Json::arrayValue);
    Json::Value diskonAlerts(Json::arrayValue);

    for (const auto& r : openArRes) {
        engine::OpenInvoice inv;
        inv.trx_id = r["trx_id"].as<int64_t>();
        inv.no_faktur = r["no_faktur"].isNull() ? "" : r["no_faktur"].as<std::string>();
        inv.kode_customer = r["kode_customer"].as<std::string>();
        inv.nama_customer = r["nama_customer"].as<std::string>();
        inv.tanggal = r["tgl"].as<std::string>();
        inv.jatuh_tempo = r["jt"].as<std::string>();
        inv.sisa_piutang = r["sisa_piutang"].as<int64_t>();
        openInvoices.push_back(inv);

        int telat = AccountingEngine::diffDays(inv.jatuh_tempo, "2026-11-30");
        if (telat > 0) {
            Json::Value al;
            al["no_faktur"] = inv.no_faktur;
            al["customer"] = inv.kode_customer + " " + inv.nama_customer;
            al["hari_terlambat"] = telat;
            al["sisa_piutang"] = static_cast<Json::Int64>(inv.sisa_piutang);
            overdueAlerts.append(al);
        }
    }

    // Peringatan aturan 2/10 utang dagang terbuka
    auto openApRes = db->execSqlSync(
        "SELECT b.no_po, v.kode_vendor, v.nama_vendor, CAST(b.tanggal AS CHAR) AS tgl, "
        "CAST(b.jatuh_tempo AS CHAR) AS jt, b.termin, b.sisa_utang "
        "FROM tb_pembelian b "
        "JOIN tb_vendor v ON b.partner_id = v.vendor_id "
        "WHERE b.sisa_utang > 0 AND b.status_dok = 'DITERIMA' AND b.termin LIKE '%2/10%'"
    );
    for (const auto& r : openApRes) {
        Json::Value al;
        al["no_po"] = r["no_po"].as<std::string>();
        al["vendor"] = r["kode_vendor"].as<std::string>() + " " + r["nama_vendor"].as<std::string>();
        al["tanggal"] = r["tgl"].as<std::string>();
        al["jatuh_tempo"] = r["jt"].as<std::string>();
        al["sisa_utang"] = static_cast<Json::Int64>(r["sisa_utang"].as<int64_t>());
        diskonAlerts.append(al);
    }

    auto aging = AccountingEngine::hitungAgingPiutang(openInvoices, "2026-11-30");

    // Peringatan ROP
    auto ropRes = db->execSqlSync(
        "SELECT i.sku_id, i.kode_sku, i.nama_item, i.stok_total, i.rop, "
        "(SELECT no_spp FROM tb_spp_draft s WHERE s.sku_id = i.sku_id AND s.status_spp = 'DRAFT' LIMIT 1) AS no_spp "
        "FROM tb_item i WHERE i.stok_total <= i.rop ORDER BY i.kode_sku"
    );
    Json::Value ropAlerts(Json::arrayValue);
    for (const auto& r : ropRes) {
        Json::Value al;
        al["sku_id"] = static_cast<Json::Int64>(r["sku_id"].as<int64_t>());
        al["kode_sku"] = r["kode_sku"].as<std::string>();
        al["nama_item"] = r["nama_item"].as<std::string>();
        al["stok_total"] = r["stok_total"].as<int>();
        al["rop"] = r["rop"].as<int>();
        al["no_spp"] = r["no_spp"].isNull() ? "" : r["no_spp"].as<std::string>();
        ropAlerts.append(al);
    }

    Json::Value body;
    body["ok"] = true;
    body["kpi"]["kas_dan_kas_kecil"] = static_cast<Json::Int64>(kasTotal);
    body["kpi"]["piutang_bruto"] = static_cast<Json::Int64>(piutangBruto);
    body["kpi"]["piutang_neto"] = static_cast<Json::Int64>(piutangNeto);
    body["kpi"]["utang_dagang"] = static_cast<Json::Int64>(utangDagang);
    body["kpi"]["persediaan_total"] = static_cast<Json::Int64>(persediaanTotal);
    body["kpi"]["pendapatan_bersih"] = static_cast<Json::Int64>(pendBersih);
    body["kpi"]["laba_bersih"] = static_cast<Json::Int64>(labaBersih);
    body["charts"]["kas_harian"] = kasChart;
    body["charts"]["penjualan_vs_hpp"] = salesChart;
    body["aging"]["belum_jatuh_tempo"] = static_cast<Json::Int64>(aging.total_belum_jt);
    body["aging"]["menunggak_1_30"] = static_cast<Json::Int64>(aging.total_menunggak_1_30);
    body["aging"]["cadangan_dihitung"] = static_cast<Json::Int64>(aging.total_cadangan);
    body["alerts"]["rop"] = ropAlerts;
    body["alerts"]["piutang_jatuh_tempo"] = overdueAlerts;
    body["alerts"]["termin_2_10"] = diskonAlerts;

    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listAkun(const drogon::HttpRequestPtr& req,
                                std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync("SELECT kode_akun, nama_akun, kategori, saldo_normal, keterangan FROM tb_akun ORDER BY kode_akun");
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["kode_akun"] = r["kode_akun"].as<std::string>();
        o["nama_akun"] = r["nama_akun"].as<std::string>();
        o["kategori"] = r["kategori"].as<std::string>();
        o["saldo_normal"] = r["saldo_normal"].as<std::string>();
        o["keterangan"] = r["keterangan"].isNull() ? "" : r["keterangan"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listVendors(const drogon::HttpRequestPtr& req,
                                   std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT v.vendor_id, v.kode_vendor, v.nama_vendor, v.termin, v.alamat, v.telepon, "
        "COALESCE(SUM(b.sisa_utang), 0) AS saldo_utang "
        "FROM tb_vendor v LEFT JOIN tb_pembelian b ON v.vendor_id = b.partner_id "
        "GROUP BY v.vendor_id, v.kode_vendor, v.nama_vendor, v.termin, v.alamat, v.telepon "
        "ORDER BY v.kode_vendor"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["vendor_id"] = static_cast<Json::Int64>(r["vendor_id"].as<int64_t>());
        o["kode_vendor"] = r["kode_vendor"].as<std::string>();
        o["nama_vendor"] = r["nama_vendor"].as<std::string>();
        o["termin"] = r["termin"].as<std::string>();
        o["alamat"] = r["alamat"].isNull() ? "" : r["alamat"].as<std::string>();
        o["telepon"] = r["telepon"].isNull() ? "" : r["telepon"].as<std::string>();
        o["saldo_utang"] = static_cast<Json::Int64>(r["saldo_utang"].as<int64_t>());
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listCustomers(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT c.customer_id, c.kode_customer, c.nama_customer, c.termin, c.alamat, c.telepon, "
        "COALESCE(SUM(p.sisa_piutang), 0) AS saldo_piutang "
        "FROM tb_customer c LEFT JOIN tb_penjualan p ON c.customer_id = p.partner_id "
        "GROUP BY c.customer_id, c.kode_customer, c.nama_customer, c.termin, c.alamat, c.telepon "
        "ORDER BY c.kode_customer"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["customer_id"] = static_cast<Json::Int64>(r["customer_id"].as<int64_t>());
        o["kode_customer"] = r["kode_customer"].as<std::string>();
        o["nama_customer"] = r["nama_customer"].as<std::string>();
        o["termin"] = r["termin"].as<std::string>();
        o["alamat"] = r["alamat"].isNull() ? "" : r["alamat"].as<std::string>();
        o["telepon"] = r["telepon"].isNull() ? "" : r["telepon"].as<std::string>();
        o["saldo_piutang"] = static_cast<Json::Int64>(r["saldo_piutang"].as<int64_t>());
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listItems(const drogon::HttpRequestPtr& req,
                                 std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT sku_id, kode_sku, nama_item, metode_valuasi, kode_akun_persediaan, "
        "rop, hpp_standar, harga_jual, stok_total, nilai_total "
        "FROM tb_item ORDER BY kode_sku"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["sku_id"] = static_cast<Json::Int64>(r["sku_id"].as<int64_t>());
        o["kode_sku"] = r["kode_sku"].as<std::string>();
        o["nama_item"] = r["nama_item"].as<std::string>();
        o["metode_valuasi"] = r["metode_valuasi"].as<std::string>();
        o["kode_akun_persediaan"] = r["kode_akun_persediaan"].as<std::string>();
        o["rop"] = r["rop"].as<int>();
        o["hpp_standar"] = static_cast<Json::Int64>(r["hpp_standar"].as<int64_t>());
        o["harga_jual"] = static_cast<Json::Int64>(r["harga_jual"].as<int64_t>());
        o["stok_total"] = r["stok_total"].as<int>();
        o["nilai_total"] = static_cast<Json::Int64>(r["nilai_total"].as<int64_t>());
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listAset(const drogon::HttpRequestPtr& req,
                                std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT aset_id, kode_aset, nama_aset, kelompok, kode_akun_aset, kode_akun_akum, "
        "CAST(tgl_perolehan AS CHAR) AS tgl_perolehan, harga_perolehan, nilai_residu, "
        "masa_manfaat_tahun, kapasitas_total, metode_penyusutan, akumulasi_tercatat, status_aset "
        "FROM tb_aset_tetap ORDER BY kode_aset"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["aset_id"] = static_cast<Json::Int64>(r["aset_id"].as<int64_t>());
        o["kode_aset"] = r["kode_aset"].as<std::string>();
        o["nama_aset"] = r["nama_aset"].as<std::string>();
        o["kelompok"] = r["kelompok"].as<std::string>();
        o["kode_akun_aset"] = r["kode_akun_aset"].as<std::string>();
        o["kode_akun_akum"] = r["kode_akun_akum"].isNull() ? "" : r["kode_akun_akum"].as<std::string>();
        o["tgl_perolehan"] = r["tgl_perolehan"].as<std::string>();
        o["harga_perolehan"] = static_cast<Json::Int64>(r["harga_perolehan"].as<int64_t>());
        o["nilai_residu"] = static_cast<Json::Int64>(r["nilai_residu"].as<int64_t>());
        o["masa_manfaat_tahun"] = r["masa_manfaat_tahun"].as<int>();
        o["kapasitas_total"] = static_cast<Json::Int64>(r["kapasitas_total"].as<int64_t>());
        o["metode_penyusutan"] = r["metode_penyusutan"].as<std::string>();
        o["akumulasi_tercatat"] = static_cast<Json::Int64>(r["akumulasi_tercatat"].as<int64_t>());
        o["status_aset"] = r["status_aset"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listKaryawan(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync(
        "SELECT karyawan_id, nik, nama, jabatan, tipe, tarif_jam, gaji_tetap, is_active "
        "FROM tb_karyawan ORDER BY nik"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["karyawan_id"] = static_cast<Json::Int64>(r["karyawan_id"].as<int64_t>());
        o["nik"] = r["nik"].as<std::string>();
        o["nama"] = r["nama"].as<std::string>();
        o["jabatan"] = r["jabatan"].as<std::string>();
        o["tipe"] = r["tipe"].as<std::string>();
        o["tarif_jam"] = static_cast<Json::Int64>(r["tarif_jam"].as<int64_t>());
        o["gaji_tetap"] = static_cast<Json::Int64>(r["gaji_tetap"].as<int64_t>());
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void MasterController::listMappingAkun(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto res = db->execSqlSync("SELECT map_id, kode_event, nama_event, akun_debit, akun_kredit, kondisi FROM tb_mapping_akun ORDER BY map_id");
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["map_id"] = static_cast<Json::Int64>(r["map_id"].as<int64_t>());
        o["kode_event"] = r["kode_event"].as<std::string>();
        o["nama_event"] = r["nama_event"].as<std::string>();
        o["akun_debit"] = r["akun_debit"].as<std::string>();
        o["akun_kredit"] = r["akun_kredit"].as<std::string>();
        o["kondisi"] = r["kondisi"].isNull() ? "" : r["kondisi"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

} // namespace semesta::controllers

