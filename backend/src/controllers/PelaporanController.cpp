#include "controllers/PelaporanController.hpp"
#include "engine/AccountingEngine.hpp"
#include "engine/DbJournalService.hpp"
#include "engine/KronologiImporter.hpp"

#include <map>
#include <stdexcept>
#include <vector>

namespace semesta::controllers {

using service::DbJournalService;
using engine::AccountingEngine;
using engine::JurnalLine;
using engine::Permission;
using engine::PeriodeStatus;

struct AccountSummaryRow {
    std::string kode_akun;
    std::string nama_akun;
    std::string kategori;
    std::string saldo_normal;
    int64_t sum_dr = 0;
    int64_t sum_cr = 0;
    int64_t net_dr = 0;
    int64_t net_cr = 0;
    int64_t normal_bal = 0;
};

static std::vector<AccountSummaryRow> computeTrialBalance(
    const drogon::orm::DbClientPtr& db,
    int64_t periodeId,
    bool includeAjp,
    bool includeClosing
) {
    std::string filter = "ju.periode_id = ?";
    if (!includeAjp) filter += " AND ju.sumber <> 'AJP' AND ju.kode_event <> 'EVT_STOCK_OPNAME'";
    if (!includeClosing) filter += " AND ju.kode_event <> 'EVT_JURNAL_PENUTUP'";

    auto res = db->execSqlSync(
        "SELECT a.kode_akun, a.nama_akun, a.kategori, a.saldo_normal, "
        "COALESCE(SUM(CASE WHEN " + filter + " THEN jd.debit ELSE 0 END), 0) AS sum_dr, "
        "COALESCE(SUM(CASE WHEN " + filter + " THEN jd.kredit ELSE 0 END), 0) AS sum_cr "
        "FROM tb_akun a "
        "LEFT JOIN tb_jurnal_detail jd ON a.kode_akun = jd.kode_akun "
        "LEFT JOIN tb_jurnal_umum ju ON jd.jurnal_id = ju.jurnal_id "
        "GROUP BY a.kode_akun, a.nama_akun, a.kategori, a.saldo_normal "
        "ORDER BY a.kode_akun",
        periodeId, periodeId
    );

    std::vector<AccountSummaryRow> rows;
    for (const auto& r : res) {
        AccountSummaryRow row;
        row.kode_akun = r["kode_akun"].as<std::string>();
        row.nama_akun = r["nama_akun"].as<std::string>();
        row.kategori = r["kategori"].as<std::string>();
        row.saldo_normal = r["saldo_normal"].as<std::string>();
        row.sum_dr = r["sum_dr"].as<int64_t>();
        row.sum_cr = r["sum_cr"].as<int64_t>();
        if (row.sum_dr == 0 && row.sum_cr == 0) continue;

        int64_t diff = row.sum_dr - row.sum_cr;
        if (diff >= 0) {
            row.net_dr = diff;
            row.net_cr = 0;
        } else {
            row.net_dr = 0;
            row.net_cr = -diff;
        }
        row.normal_bal = (row.saldo_normal == "K") ? (row.sum_cr - row.sum_dr) : (row.sum_dr - row.sum_cr);
        if (row.net_dr > 0 || row.net_cr > 0) {
            rows.push_back(row);
        }
    }
    return rows;
}

void PelaporanController::listJurnal(const drogon::HttpRequestPtr& req,
                                     std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto periode = DbJournalService::getActivePeriode(db);
    std::string sumber = req->getParameter("sumber");

    drogon::orm::Result hdrRes = sumber.empty()
        ? db->execSqlSync(
            "SELECT jurnal_id, CAST(tanggal AS CHAR) AS tgl, no_bukti, kode_event, sumber, keterangan, total_debit, total_kredit, created_by "
            "FROM tb_jurnal_umum WHERE periode_id = ? ORDER BY tanggal ASC, jurnal_id ASC",
            periode.periode_id)
        : db->execSqlSync(
            "SELECT jurnal_id, CAST(tanggal AS CHAR) AS tgl, no_bukti, kode_event, sumber, keterangan, total_debit, total_kredit, created_by "
            "FROM tb_jurnal_umum WHERE periode_id = ? AND sumber = ? ORDER BY tanggal ASC, jurnal_id ASC",
            periode.periode_id, sumber);

    auto detRes = db->execSqlSync(
        "SELECT jd.jurnal_id, jd.kode_akun, a.nama_akun, jd.debit, jd.kredit, jd.uraian "
        "FROM tb_jurnal_detail jd JOIN tb_akun a ON jd.kode_akun = a.kode_akun "
        "JOIN tb_jurnal_umum ju ON jd.jurnal_id = ju.jurnal_id WHERE ju.periode_id = ? ORDER BY jd.detail_id ASC",
        periode.periode_id
    );

    Json::Value detMap;
    for (const auto& d : detRes) {
        std::string key = std::to_string(d["jurnal_id"].as<int64_t>());
        Json::Value line;
        line["kode_akun"] = d["kode_akun"].as<std::string>();
        line["nama_akun"] = d["nama_akun"].as<std::string>();
        line["debit"] = static_cast<Json::Int64>(d["debit"].as<int64_t>());
        line["kredit"] = static_cast<Json::Int64>(d["kredit"].as<int64_t>());
        line["uraian"] = d["uraian"].isNull() ? "" : d["uraian"].as<std::string>();
        detMap[key].append(line);
    }

    Json::Value arr(Json::arrayValue);
    int64_t grandDr = 0, grandCr = 0;
    for (const auto& r : hdrRes) {
        int64_t jid = r["jurnal_id"].as<int64_t>();
        int64_t dr = r["total_debit"].as<int64_t>();
        int64_t cr = r["total_kredit"].as<int64_t>();
        grandDr += dr;
        grandCr += cr;
        Json::Value o;
        o["jurnal_id"] = static_cast<Json::Int64>(jid);
        o["tanggal"] = r["tgl"].as<std::string>();
        o["no_bukti"] = r["no_bukti"].as<std::string>();
        o["kode_event"] = r["kode_event"].as<std::string>();
        o["sumber"] = r["sumber"].as<std::string>();
        o["keterangan"] = r["keterangan"].as<std::string>();
        o["total_debit"] = static_cast<Json::Int64>(dr);
        o["total_kredit"] = static_cast<Json::Int64>(cr);
        o["created_by"] = r["created_by"].as<std::string>();
        o["lines"] = detMap.isMember(std::to_string(jid)) ? detMap[std::to_string(jid)] : Json::Value(Json::arrayValue);
        arr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["total_debit"] = static_cast<Json::Int64>(grandDr);
    body["total_kredit"] = static_cast<Json::Int64>(grandCr);
    body["seimbang"] = (grandDr == grandCr);
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::bukuBesar(const drogon::HttpRequestPtr& req,
                                    std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto periode = DbJournalService::getActivePeriode(db);
    std::string kodeAkun = req->getParameter("kode_akun");

    drogon::orm::Result res = kodeAkun.empty()
        ? db->execSqlSync(
            "SELECT CAST(tanggal AS CHAR) AS tgl, no_bukti, sumber, keterangan, kode_akun, nama_akun, saldo_normal, debit, kredit, uraian "
            "FROM tb_buku_besar WHERE periode_id = ? AND kode_event <> 'EVT_JURNAL_PENUTUP' ORDER BY kode_akun, tanggal, jurnal_id, detail_id",
            periode.periode_id)
        : db->execSqlSync(
            "SELECT CAST(tanggal AS CHAR) AS tgl, no_bukti, sumber, keterangan, kode_akun, nama_akun, saldo_normal, debit, kredit, uraian "
            "FROM tb_buku_besar WHERE periode_id = ? AND kode_akun = ? AND kode_event <> 'EVT_JURNAL_PENUTUP' ORDER BY tanggal, jurnal_id, detail_id",
            periode.periode_id, kodeAkun);

    std::map<std::string, int64_t> running;
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        std::string ak = r["kode_akun"].as<std::string>();
        std::string norm = r["saldo_normal"].as<std::string>();
        int64_t dr = r["debit"].as<int64_t>();
        int64_t cr = r["kredit"].as<int64_t>();
        running[ak] += (norm == "K") ? (cr - dr) : (dr - cr);

        Json::Value o;
        o["tanggal"] = r["tgl"].as<std::string>();
        o["no_bukti"] = r["no_bukti"].as<std::string>();
        o["sumber"] = r["sumber"].as<std::string>();
        o["keterangan"] = r["keterangan"].as<std::string>();
        o["kode_akun"] = ak;
        o["nama_akun"] = r["nama_akun"].as<std::string>();
        o["saldo_normal"] = norm;
        o["debit"] = static_cast<Json::Int64>(dr);
        o["kredit"] = static_cast<Json::Int64>(cr);
        o["uraian"] = r["uraian"].isNull() ? "" : r["uraian"].as<std::string>();
        o["saldo_berjalan"] = static_cast<Json::Int64>(running[ak]);
        arr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::neracaSaldo(const drogon::HttpRequestPtr& req,
                                      std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto periode = DbJournalService::getActivePeriode(db);
    std::string mode = req->getParameter("mode"); // "sebelum_ajp" | "setelah_ajp" (default) | "setelah_penutup"
    bool incAjp = (mode != "sebelum_ajp");
    bool incClose = (mode == "setelah_penutup");

    auto rows = computeTrialBalance(db, periode.periode_id, incAjp, incClose);
    Json::Value arr(Json::arrayValue);
    int64_t totDr = 0, totCr = 0;
    for (const auto& r : rows) {
        totDr += r.net_dr;
        totCr += r.net_cr;
        Json::Value o;
        o["kode_akun"] = r.kode_akun;
        o["nama_akun"] = r.nama_akun;
        o["kategori"] = r.kategori;
        o["saldo_normal"] = r.saldo_normal;
        o["debit"] = static_cast<Json::Int64>(r.net_dr);
        o["kredit"] = static_cast<Json::Int64>(r.net_cr);
        arr.append(o);
    }

    Json::Value body;
    body["ok"] = true;
    body["mode"] = mode.empty() ? "setelah_ajp" : mode;
    body["total_debit"] = static_cast<Json::Int64>(totDr);
    body["total_kredit"] = static_cast<Json::Int64>(totCr);
    body["seimbang"] = (totDr == totCr);
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::laporanKeuangan(const drogon::HttpRequestPtr& req,
                                          std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto periode = DbJournalService::getActivePeriode(db);
    auto rows = computeTrialBalance(db, periode.periode_id, true, false);
    std::map<std::string, int64_t> bal;
    for (const auto& r : rows) {
        bal[r.kode_akun] = r.normal_bal;
    }

    // --- 1. Laporan Laba Rugi ---
    int64_t penjualan = bal["4.1.1.01"];
    int64_t pendJasa = bal["4.1.2.01"];
    int64_t returJual = bal["4.1.3.01"];
    int64_t diskonJual = bal["4.1.3.02"];
    int64_t pendBersih = penjualan + pendJasa - returJual - diskonJual;

    int64_t hppDanSelisih = bal["5.1.1.01"] + bal["5.1.3.01"];
    int64_t bebanGaji = bal["6.1.1.01"];
    int64_t bebanNotarisIzinAsuransi = bal["6.1.2.01"] + bal["6.1.2.02"] + bal["6.1.3.01"];
    int64_t bebanKirimPerlengkapanPiutang = bal["6.1.4.01"] + bal["6.1.5.01"] + bal["6.1.6.01"];
    int64_t bebanDepresiasiAmort = bal["6.1.7.01"] + bal["6.1.7.02"] + bal["6.1.7.03"];
    int64_t totalBebanUsaha = hppDanSelisih + bebanGaji + bebanNotarisIzinAsuransi + bebanKirimPerlengkapanPiutang + bebanDepresiasiAmort;

    int64_t pendDenda = bal["4.2.1.01"];
    int64_t bebanBunga = bal["6.2.1.01"];
    int64_t bebanDenda = bal["6.2.2.01"];
    int64_t rugiAset = bal["6.2.3.01"];
    int64_t totalBebanLain = bebanBunga + bebanDenda + rugiAset;
    int64_t labaBersih = pendBersih - totalBebanUsaha + pendDenda - totalBebanLain;

    // --- 2. Laporan Perubahan Ekuitas ---
    int64_t modalSaham = bal["3.1.1.01"];
    int64_t saldoLabaAwal = bal["3.1.2.01"];
    int64_t dividen = bal["3.1.3.01"];
    int64_t saldoLabaAkhir = saldoLabaAwal + labaBersih - dividen;
    int64_t totalEkuitas = modalSaham + saldoLabaAkhir;

    // --- 3. Laporan Posisi Keuangan ---
    int64_t kasDanKasKecil = bal["1.1.1.01"] + bal["1.1.1.02"];
    int64_t piutangBruto = bal["1.1.2.01"];
    int64_t cadanganPiutang = bal["1.1.2.02"];
    int64_t piutangNeto = piutangBruto - cadanganPiutang;
    int64_t persediaanTotal = bal["1.1.3.01"] + bal["1.1.3.02"] + bal["1.1.3.03"];
    int64_t perlengkapanAsuransi = bal["1.1.4.01"] + bal["1.1.4.02"];
    int64_t totalAsetLancar = kasDanKasKecil + piutangNeto + persediaanTotal + perlengkapanAsuransi;

    int64_t tanah = bal["1.2.1.01"];
    int64_t gedungNeto = bal["1.2.1.02"] - bal["1.2.1.03"];
    int64_t mesinNeto = bal["1.2.1.04"] - bal["1.2.1.05"];
    int64_t kendaraanNeto = bal["1.2.1.06"] - bal["1.2.1.07"];
    int64_t gedungPeralatanKendaraanNeto = gedungNeto + mesinNeto + kendaraanNeto;
    int64_t sdaNeto = bal["1.2.2.01"] - bal["1.2.2.02"];
    int64_t merekNeto = bal["1.2.3.01"] - bal["1.2.3.02"];
    int64_t totalAsetTidakLancar = tanah + gedungPeralatanKendaraanNeto + sdaNeto + merekNeto;
    int64_t totalAset = totalAsetLancar + totalAsetTidakLancar;

    int64_t utangDagang = bal["2.1.1.01"];
    int64_t utangGaji = bal["2.1.2.01"];
    int64_t utangBunga = bal["2.1.2.03"];
    int64_t utangJangkaPendek = bal["2.1.3.01"];
    int64_t totalLiabilitasPendek = utangDagang + utangGaji + utangBunga + utangJangkaPendek;
    int64_t utangBank = bal["2.2.1.01"];
    int64_t utangObligasi = bal["2.2.2.01"];
    int64_t totalLiabilitasPanjang = utangBank + utangObligasi;
    int64_t totalLiabilitas = totalLiabilitasPendek + totalLiabilitasPanjang;

    // Aging live untuk CALK No. 4
    auto openArRes = db->execSqlSync(
        "SELECT p.trx_id, COALESCE(p.no_faktur, p.no_so) AS no_faktur, c.kode_customer, c.nama_customer, "
        "CAST(p.tanggal AS CHAR) AS tgl, CAST(p.jatuh_tempo AS CHAR) AS jt, p.sisa_piutang "
        "FROM tb_penjualan p JOIN tb_customer c ON p.partner_id = c.customer_id "
        "WHERE p.sisa_piutang > 0 AND p.status_dok IN ('TERKIRIM', 'PARSIAL')"
    );
    std::vector<engine::OpenInvoice> openInvs;
    for (const auto& r : openArRes) {
        openInvs.push_back({r["trx_id"].as<int64_t>(), r["no_faktur"].as<std::string>(),
                            r["kode_customer"].as<std::string>(), r["nama_customer"].as<std::string>(),
                            r["tgl"].as<std::string>(), r["jt"].as<std::string>(), r["sisa_piutang"].as<int64_t>()});
    }
    auto aging = AccountingEngine::hitungAgingPiutang(openInvs, "2026-11-30");

    Json::Value body;
    body["ok"] = true;
    body["periode"]["bulan_tahun"] = periode.bulan_tahun;
    body["periode"]["status_periode"] = periode.status_str;

    // Laba Rugi
    auto& lr = body["laba_rugi"];
    lr["penjualan"] = static_cast<Json::Int64>(penjualan);
    lr["pendapatan_jasa"] = static_cast<Json::Int64>(pendJasa);
    lr["retur_penjualan"] = static_cast<Json::Int64>(returJual);
    lr["diskon_penjualan"] = static_cast<Json::Int64>(diskonJual);
    lr["pendapatan_bersih"] = static_cast<Json::Int64>(pendBersih);
    lr["hpp"] = static_cast<Json::Int64>(bal["5.1.1.01"]);
    lr["selisih_persediaan"] = static_cast<Json::Int64>(bal["5.1.3.01"]);
    lr["hpp_dan_selisih"] = static_cast<Json::Int64>(hppDanSelisih);
    lr["beban_gaji"] = static_cast<Json::Int64>(bebanGaji);
    lr["beban_notaris_izin_asuransi"] = static_cast<Json::Int64>(bebanNotarisIzinAsuransi);
    lr["beban_kirim_perlengkapan_piutang"] = static_cast<Json::Int64>(bebanKirimPerlengkapanPiutang);
    lr["beban_depresiasi_deplesi_amortisasi"] = static_cast<Json::Int64>(bebanDepresiasiAmort);
    lr["total_beban_usaha"] = static_cast<Json::Int64>(totalBebanUsaha);
    lr["pendapatan_lain"] = static_cast<Json::Int64>(pendDenda);
    lr["beban_lain"] = static_cast<Json::Int64>(totalBebanLain);
    lr["laba_bersih"] = static_cast<Json::Int64>(labaBersih);

    // Perubahan Ekuitas
    auto& ek = body["perubahan_ekuitas"];
    ek["modal_saham_awal"] = 0;
    ek["setoran_modal_saham"] = static_cast<Json::Int64>(modalSaham);
    ek["saldo_laba_awal"] = static_cast<Json::Int64>(saldoLabaAwal);
    ek["laba_bersih"] = static_cast<Json::Int64>(labaBersih);
    ek["dividen"] = static_cast<Json::Int64>(dividen);
    ek["saldo_laba_akhir"] = static_cast<Json::Int64>(saldoLabaAkhir);
    ek["total_ekuitas"] = static_cast<Json::Int64>(totalEkuitas);

    // Posisi Keuangan
    auto& nr = body["posisi_keuangan"];
    nr["kas_dan_kas_kecil"] = static_cast<Json::Int64>(kasDanKasKecil);
    nr["piutang_neto"] = static_cast<Json::Int64>(piutangNeto);
    nr["persediaan"] = static_cast<Json::Int64>(persediaanTotal);
    nr["perlengkapan_dan_asuransi"] = static_cast<Json::Int64>(perlengkapanAsuransi);
    nr["total_aset_lancar"] = static_cast<Json::Int64>(totalAsetLancar);
    nr["tanah"] = static_cast<Json::Int64>(tanah);
    nr["gedung_peralatan_kendaraan_neto"] = static_cast<Json::Int64>(gedungPeralatanKendaraanNeto);
    nr["sda_neto"] = static_cast<Json::Int64>(sdaNeto);
    nr["merek_neto"] = static_cast<Json::Int64>(merekNeto);
    nr["total_aset_tidak_lancar"] = static_cast<Json::Int64>(totalAsetTidakLancar);
    nr["total_aset"] = static_cast<Json::Int64>(totalAset);
    nr["utang_dagang"] = static_cast<Json::Int64>(utangDagang);
    nr["utang_gaji"] = static_cast<Json::Int64>(utangGaji);
    nr["utang_bunga"] = static_cast<Json::Int64>(utangBunga);
    nr["utang_jangka_pendek"] = static_cast<Json::Int64>(utangJangkaPendek);
    nr["total_liabilitas_pendek"] = static_cast<Json::Int64>(totalLiabilitasPendek);
    nr["utang_bank"] = static_cast<Json::Int64>(utangBank);
    nr["utang_obligasi"] = static_cast<Json::Int64>(utangObligasi);
    nr["total_liabilitas_panjang"] = static_cast<Json::Int64>(totalLiabilitasPanjang);
    nr["total_liabilitas"] = static_cast<Json::Int64>(totalLiabilitas);
    nr["modal_saham"] = static_cast<Json::Int64>(modalSaham);
    nr["saldo_laba"] = static_cast<Json::Int64>(saldoLabaAkhir);
    nr["total_ekuitas"] = static_cast<Json::Int64>(totalEkuitas);
    nr["total_liabilitas_ekuitas"] = static_cast<Json::Int64>(totalLiabilitas + totalEkuitas);
    nr["seimbang"] = (totalAset == (totalLiabilitas + totalEkuitas));

    // CALK Catatan 1-12
    auto& calk = body["calk"];
    calk["cat_1_kepatuhan"] = "Manajemen menyatakan bahwa laporan keuangan PT RUPA TAPAK untuk periode yang berakhir pada tanggal 30 November 2026 telah disusun sesuai dengan Standar Akuntansi Keuangan Entitas Mikro, Kecil, dan Menengah (SAK EMKM). Entitas didirikan 01 September 2026 di Jl. Merapi Raya No. 45, Surakarta.";
    calk["cat_2_kebijakan"] = "Basis akrual, biaya historis, mata uang Rupiah, non-PKP (tanpa PPN). Persediaan menggunakan sistem perpetual dengan tiga metode (Selective Costing, FIFO, Moving Average). Kas Kecil menggunakan sistem dana tetap (Imprest) Rp 5.000.000.";
    calk["cat_3_kas"]["kas_dan_bank"] = static_cast<Json::Int64>(bal["1.1.1.01"]);
    calk["cat_3_kas"]["kas_kecil"] = static_cast<Json::Int64>(bal["1.1.1.02"]);
    calk["cat_3_kas"]["total"] = static_cast<Json::Int64>(kasDanKasKecil);

    calk["cat_4_piutang"]["bruto"] = static_cast<Json::Int64>(piutangBruto);
    calk["cat_4_piutang"]["belum_jt"] = static_cast<Json::Int64>(aging.total_belum_jt);
    calk["cat_4_piutang"]["menunggak_1_30"] = static_cast<Json::Int64>(aging.total_menunggak_1_30 + aging.total_menunggak_gt_30);
    calk["cat_4_piutang"]["cadangan_tercatat"] = static_cast<Json::Int64>(cadanganPiutang);
    calk["cat_4_piutang"]["cadangan_aging"] = static_cast<Json::Int64>(aging.total_cadangan);
    calk["cat_4_piutang"]["neto"] = static_cast<Json::Int64>(piutangNeto);

    calk["cat_5_persediaan"]["kulit_selective"] = static_cast<Json::Int64>(bal["1.1.3.01"]);
    calk["cat_5_persediaan"]["sekolah_fifo"] = static_cast<Json::Int64>(bal["1.1.3.02"]);
    calk["cat_5_persediaan"]["tas_movavg"] = static_cast<Json::Int64>(bal["1.1.3.03"]);
    calk["cat_5_persediaan"]["total_persediaan"] = static_cast<Json::Int64>(persediaanTotal);
    calk["cat_5_persediaan"]["perlengkapan"] = static_cast<Json::Int64>(bal["1.1.4.01"]);
    calk["cat_5_persediaan"]["asuransi_dimuka"] = static_cast<Json::Int64>(bal["1.1.4.02"]);

    calk["cat_6_aset"]["tanah"] = static_cast<Json::Int64>(tanah);
    calk["cat_6_aset"]["gedung_cost"] = static_cast<Json::Int64>(bal["1.2.1.02"]);
    calk["cat_6_aset"]["gedung_akum"] = static_cast<Json::Int64>(bal["1.2.1.03"]);
    calk["cat_6_aset"]["mesin_cost"] = static_cast<Json::Int64>(bal["1.2.1.04"]);
    calk["cat_6_aset"]["mesin_akum"] = static_cast<Json::Int64>(bal["1.2.1.05"]);
    calk["cat_6_aset"]["kendaraan_cost"] = static_cast<Json::Int64>(bal["1.2.1.06"]);
    calk["cat_6_aset"]["kendaraan_akum"] = static_cast<Json::Int64>(bal["1.2.1.07"]);
    calk["cat_6_aset"]["sda_cost"] = static_cast<Json::Int64>(bal["1.2.2.01"]);
    calk["cat_6_aset"]["sda_akum"] = static_cast<Json::Int64>(bal["1.2.2.02"]);
    calk["cat_6_aset"]["merek_cost"] = static_cast<Json::Int64>(bal["1.2.3.01"]);
    calk["cat_6_aset"]["merek_akum"] = static_cast<Json::Int64>(bal["1.2.3.02"]);

    calk["cat_7_utang_lancar"]["utang_dagang"] = static_cast<Json::Int64>(utangDagang);
    calk["cat_7_utang_lancar"]["utang_bunga"] = static_cast<Json::Int64>(utangBunga);
    calk["cat_7_utang_lancar"]["utang_gaji"] = static_cast<Json::Int64>(utangGaji);

    calk["cat_8_utang_bank_obligasi"]["utang_bank_lancar"] = static_cast<Json::Int64>(utangJangkaPendek);
    calk["cat_8_utang_bank_obligasi"]["utang_bank_panjang"] = static_cast<Json::Int64>(utangBank);
    calk["cat_8_utang_bank_obligasi"]["utang_obligasi"] = static_cast<Json::Int64>(utangObligasi);

    calk["cat_9_ekuitas"]["modal_saham"] = static_cast<Json::Int64>(modalSaham);
    calk["cat_9_ekuitas"]["dividen"] = static_cast<Json::Int64>(dividen);
    calk["cat_9_ekuitas"]["saldo_laba"] = static_cast<Json::Int64>(saldoLabaAkhir);

    calk["cat_10_pendapatan"]["penjualan"] = static_cast<Json::Int64>(penjualan);
    calk["cat_10_pendapatan"]["jasa"] = static_cast<Json::Int64>(pendJasa);
    calk["cat_10_pendapatan"]["retur"] = static_cast<Json::Int64>(returJual);
    calk["cat_10_pendapatan"]["diskon"] = static_cast<Json::Int64>(diskonJual);
    calk["cat_10_pendapatan"]["bersih"] = static_cast<Json::Int64>(pendBersih);

    calk["cat_11_beban"]["hpp"] = static_cast<Json::Int64>(bal["5.1.1.01"]);
    calk["cat_11_beban"]["selisih_persediaan"] = static_cast<Json::Int64>(bal["5.1.3.01"]);
    calk["cat_11_beban"]["gaji"] = static_cast<Json::Int64>(bebanGaji);
    calk["cat_11_beban"]["notaris"] = static_cast<Json::Int64>(bal["6.1.2.01"]);
    calk["cat_11_beban"]["perijinan"] = static_cast<Json::Int64>(bal["6.1.2.02"]);
    calk["cat_11_beban"]["asuransi"] = static_cast<Json::Int64>(bal["6.1.3.01"]);
    calk["cat_11_beban"]["pengiriman"] = static_cast<Json::Int64>(bal["6.1.4.01"]);
    calk["cat_11_beban"]["perlengkapan"] = static_cast<Json::Int64>(bal["6.1.5.01"]);
    calk["cat_11_beban"]["kerugian_piutang"] = static_cast<Json::Int64>(bal["6.1.6.01"]);
    calk["cat_11_beban"]["depresiasi"] = static_cast<Json::Int64>(bal["6.1.7.01"]);
    calk["cat_11_beban"]["deplesi"] = static_cast<Json::Int64>(bal["6.1.7.02"]);
    calk["cat_11_beban"]["amortisasi"] = static_cast<Json::Int64>(bal["6.1.7.03"]);

    calk["cat_12_lain"]["pendapatan_denda"] = static_cast<Json::Int64>(pendDenda);
    calk["cat_12_lain"]["beban_bunga"] = static_cast<Json::Int64>(bebanBunga);
    calk["cat_12_lain"]["beban_denda"] = static_cast<Json::Int64>(bebanDenda);
    calk["cat_12_lain"]["rugi_aset"] = static_cast<Json::Int64>(rugiAset);

    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::postPendanaan(const drogon::HttpRequestPtr& req,
                                        std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::REPORT_FULL_ACCESS, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json || !json->isMember("jenis") || !json->isMember("nominal")) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "jenis dan nominal wajib diisi."));
        return;
    }
    std::string jenis = (*json)["jenis"].asString();
    int64_t nominal = (*json)["nominal"].asInt64();
    std::string tanggal = json->get("tanggal", "2026-11-29").asString();
    std::string ket = json->get("keterangan", "Transaksi pendanaan " + jenis).asString();
    if (nominal <= 0) { cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Nominal harus > 0.")); return; }

    auto trans = db->newTransaction();
    try {
        std::vector<JurnalLine> lines;
        std::string evt;
        std::string prefix = (jenis == "DIVIDEN" || jenis == "OBLIGASI_LUNAS") ? "BKK-" : "BKM-";
        std::string noBukti = DbJournalService::nextJournalProof(trans, prefix);

        if (jenis == "MODAL_AWAL" || jenis == "SAHAM_TAMBAHAN") {
            evt = "EVT_MODAL_SAHAM";
            lines = {{"1.1.1.01", "Kas dan Bank", nominal, 0, ket}, {"3.1.1.01", "Modal Saham", 0, nominal, ket}};
        } else if (jenis == "DIVIDEN") {
            evt = "EVT_DIVIDEN";
            lines = {{"3.1.3.01", "Dividen", nominal, 0, ket}, {"1.1.1.01", "Kas dan Bank", 0, nominal, ket}};
        } else if (jenis == "OBLIGASI_TERBIT") {
            evt = "EVT_OBLIGASI_TERBIT";
            lines = {{"1.1.1.01", "Kas dan Bank", nominal, 0, ket}, {"2.2.2.01", "Utang Obligasi", 0, nominal, ket}};
        } else if (jenis == "OBLIGASI_LUNAS") {
            evt = "EVT_OBLIGASI_LUNAS";
            lines = {{"2.2.2.01", "Utang Obligasi", nominal, 0, ket}, {"1.1.1.01", "Kas dan Bank", 0, nominal, ket}};
        } else {
            throw std::runtime_error("Jenis pendanaan tidak dikenal.");
        }

        auto eqRes = trans->execSqlSync(
            "INSERT INTO tb_ekuitas (no_bukti, tanggal, jenis, nominal, keterangan, created_by) VALUES (?, ?, ?, ?, ?, ?)",
            noBukti, tanggal, jenis, nominal, ket, user.username
        );
        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, tanggal, noBukti, evt, "EKUITAS", static_cast<int64_t>(eqRes.insertId()),
            ket, lines, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["no_bukti"] = noBukti;
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, ex.what()));
    }
}

void PelaporanController::getParameter(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::authenticate(req, db, user, errResp)) { cb(errResp); return; }

    auto periode = DbJournalService::getActivePeriode(db);
    auto r = db->execSqlSync(
        "SELECT jam_mesin_pakai, dasar_penyusutan_mesin, sda_kg_realisasi, reklasifikasi_utang_bank, diskon_tunai_p16_18_aktif "
        "FROM tb_parameter_periode WHERE periode_id = ?", periode.periode_id
    );
    Json::Value body;
    body["ok"] = true;
    if (!r.empty()) {
        body["jam_mesin_pakai"] = r[0]["jam_mesin_pakai"].as<int>();
        body["dasar_penyusutan_mesin"] = static_cast<Json::Int64>(r[0]["dasar_penyusutan_mesin"].as<int64_t>());
        body["sda_kg_realisasi"] = r[0]["sda_kg_realisasi"].as<int>();
        body["reklasifikasi_utang_bank"] = static_cast<Json::Int64>(r[0]["reklasifikasi_utang_bank"].as<int64_t>());
        body["diskon_tunai_p16_18_aktif"] = r[0]["diskon_tunai_p16_18_aktif"].as<int>() == 1;
    }
    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::updateParameter(const drogon::HttpRequestPtr& req,
                                          std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::REPORT_FULL_ACCESS, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto json = req->getJsonObject();
    if (!json) { cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Body JSON diperlukan.")); return; }

    int jam = json->get("jam_mesin_pakai", 600).asInt();
    int64_t dasar = json->get("dasar_penyusutan_mesin", 60000000).asInt64();
    int kg = json->get("sda_kg_realisasi", 1000).asInt();
    int64_t reklas = json->get("reklasifikasi_utang_bank", 40000000).asInt64();
    int diskonAktif = json->get("diskon_tunai_p16_18_aktif", false).asBool() ? 1 : 0;

    db->execSqlSync(
        "UPDATE tb_parameter_periode SET jam_mesin_pakai = ?, dasar_penyusutan_mesin = ?, sda_kg_realisasi = ?, "
        "reklasifikasi_utang_bank = ?, diskon_tunai_p16_18_aktif = ?, updated_by = ? WHERE periode_id = ?",
        jam, dasar, kg, reklas, diskonAktif, user.username, periode.periode_id
    );

    Json::Value body;
    body["ok"] = true;
    body["message"] = "Parameter akhir periode berhasil diperbarui.";
    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::generateAjp(const drogon::HttpRequestPtr& req,
                                      std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::REPORT_FULL_ACCESS, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) { cb(DbJournalService::errorResponse(drogon::k403Forbidden, "Periode CLOSED.")); return; }

    auto pRes = db->execSqlSync(
        "SELECT jam_mesin_pakai, dasar_penyusutan_mesin, sda_kg_realisasi, reklasifikasi_utang_bank "
        "FROM tb_parameter_periode WHERE periode_id = ?", periode.periode_id
    );

    engine::AjpParams p;
    if (!pRes.empty()) {
        p.jam_mesin_pakai = pRes[0]["jam_mesin_pakai"].as<int>();
        p.dasar_penyusutan_mesin = pRes[0]["dasar_penyusutan_mesin"].as<int64_t>();
        p.sda_realisasi_kg = pRes[0]["sda_kg_realisasi"].as<int>();
        p.reklasifikasi_utang_bank = pRes[0]["reklasifikasi_utang_bank"].as<int64_t>();
    }
    auto calc = AccountingEngine::hitungAjpAkhirPeriode(p);

    // Hitung selisih cadangan piutang yang perlu disesuaikan dari aging terbuka
    auto openArRes = db->execSqlSync(
        "SELECT p.trx_id, COALESCE(p.no_faktur, p.no_so) AS no_faktur, c.kode_customer, c.nama_customer, "
        "CAST(p.tanggal AS CHAR) AS tgl, CAST(p.jatuh_tempo AS CHAR) AS jt, p.sisa_piutang "
        "FROM tb_penjualan p JOIN tb_customer c ON p.partner_id = c.customer_id "
        "WHERE p.sisa_piutang > 0 AND p.status_dok IN ('TERKIRIM', 'PARSIAL')"
    );
    std::vector<engine::OpenInvoice> invs;
    for (const auto& r : openArRes) {
        invs.push_back({r["trx_id"].as<int64_t>(), r["no_faktur"].as<std::string>(),
                        r["kode_customer"].as<std::string>(), r["nama_customer"].as<std::string>(),
                        r["tgl"].as<std::string>(), r["jt"].as<std::string>(), r["sisa_piutang"].as<int64_t>()});
    }
    auto aging = AccountingEngine::hitungAgingPiutang(invs, "2026-11-30");

    auto json = req->getJsonObject();
    bool previewOnly = json ? json->get("preview", true).asBool() : true;

    Json::Value body;
    body["ok"] = true;
    body["preview"] = previewOnly;
    body["depresiasi_gedung"] = static_cast<Json::Int64>(calc.depresiasi_gedung);
    body["depresiasi_mesin"] = static_cast<Json::Int64>(calc.depresiasi_mesin);
    body["depresiasi_kendaraan"] = static_cast<Json::Int64>(calc.depresiasi_kendaraan);
    body["total_depresiasi"] = static_cast<Json::Int64>(calc.total_depresiasi);
    body["deplesi_sda"] = static_cast<Json::Int64>(calc.deplesi_sda);
    body["amortisasi_merek"] = static_cast<Json::Int64>(calc.amortisasi_merek);
    body["beban_asuransi"] = static_cast<Json::Int64>(calc.beban_asuransi);
    body["cadangan_piutang_target"] = static_cast<Json::Int64>(aging.total_cadangan);
    body["beban_bunga"] = static_cast<Json::Int64>(calc.total_beban_bunga);
    body["reklasifikasi_bank"] = static_cast<Json::Int64>(calc.reklasifikasi_bank);

    if (previewOnly) {
        cb(DbJournalService::jsonResponse(body));
        return;
    }

    // Jika preview == false, cek apakah AJP belum pernah diposting lalu posting AJP baru
    auto existingAjp = db->execSqlSync("SELECT COUNT(*) AS cnt FROM tb_jurnal_penyesuaian WHERE periode_id = ?", periode.periode_id);
    if (existingAjp[0]["cnt"].as<int64_t>() > 0) {
        cb(DbJournalService::errorResponse(drogon::k409Conflict, "AJP untuk periode ini sudah diposting. Gunakan parameter + Impor Ulang jika ingin mengkalkulasi ulang dari awal."));
        return;
    }

    auto trans = db->newTransaction();
    try {
        int64_t j1 = DbJournalService::postJournalInTx(
            trans, periode.periode_id, "2026-11-30", "AJP-001", "EVT_AJP_DEPRESIASI", "AJP", 1,
            "AJP-001 Depresiasi Aset Tetap (3 Metode)",
            {{"6.1.7.01", "Beban Depresiasi Aset Tetap", calc.total_depresiasi, 0, "Depresiasi 3 bulan"},
             {"1.2.1.03", "Akumulasi Depresiasi Gedung dan Bangunan", 0, calc.depresiasi_gedung, "Garis Lurus"},
             {"1.2.1.05", "Akumulasi Depresiasi Peralatan & Mesin", 0, calc.depresiasi_mesin, "Jam Pemakaian"},
             {"1.2.1.07", "Akumulasi Depresiasi Kendaraan", 0, calc.depresiasi_kendaraan, "Saldo Menurun Ganda"}},
            user.username
        );
        trans->execSqlSync("INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, keterangan, created_by) VALUES ('AJP-001', ?, '2026-11-30', 'DEPRESIASI', ?, 'Depresiasi 3 metode', ?)", periode.periode_id, j1, user.username);

        int64_t j2 = DbJournalService::postJournalInTx(
            trans, periode.periode_id, "2026-11-30", "AJP-002", "EVT_AJP_DEPLESI_AMORT", "AJP", 2,
            "AJP-002 Deplesi SDA & Amortisasi Merek",
            {{"6.1.7.02", "Beban Deplesi Sumber Daya Alam", calc.deplesi_sda, 0, "Deplesi SDA"},
             {"6.1.7.03", "Beban Amortisasi Hak Merek Dagang & Lisensi", calc.amortisasi_merek, 0, "Amortisasi Merek"},
             {"1.2.2.02", "Akumulasi Deplesi Sumber Daya Alam", 0, calc.deplesi_sda, "Akum Deplesi"},
             {"1.2.3.02", "Akumulasi Amortisasi Hak Merek Dagang & Lisensi", 0, calc.amortisasi_merek, "Akum Amortisasi"}},
            user.username
        );
        trans->execSqlSync("INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, keterangan, created_by) VALUES ('AJP-002', ?, '2026-11-30', 'DEPLESI_AMORT', ?, 'Deplesi & Amortisasi', ?)", periode.periode_id, j2, user.username);

        int64_t j3 = DbJournalService::postJournalInTx(
            trans, periode.periode_id, "2026-11-30", "AJP-003", "EVT_AJP_PIUTANG", "AJP", 3,
            "AJP-003 Beban Asuransi & Cadangan Piutang Aging",
            {{"6.1.3.01", "Beban Asuransi", calc.beban_asuransi, 0, "Asuransi 3 bln"},
             {"6.1.6.01", "Beban Kerugian Piutang", aging.total_cadangan, 0, "Aging piutang"},
             {"1.1.4.02", "Asuransi Dibayar di Muka", 0, calc.beban_asuransi, "Pengurang premi"},
             {"1.1.2.02", "Cadangan Kerugian Piutang", 0, aging.total_cadangan, "Cadangan piutang"}},
            user.username
        );
        trans->execSqlSync("INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, keterangan, created_by) VALUES ('AJP-003', ?, '2026-11-30', 'ASURANSI_PIUTANG', ?, 'Asuransi & Aging Piutang', ?)", periode.periode_id, j3, user.username);

        int64_t j4 = DbJournalService::postJournalInTx(
            trans, periode.periode_id, "2026-11-30", "AJP-004", "EVT_AJP_BUNGA_REKLAS", "AJP", 4,
            "AJP-004 Bunga Terutang & Reklasifikasi Utang Bank",
            {{"6.2.1.01", "Beban Bunga", calc.total_beban_bunga, 0, "Bunga akrual"},
             {"2.1.2.03", "Utang Bunga", 0, calc.total_beban_bunga, "Utang bunga"},
             {"2.2.1.01", "Utang Bank", calc.reklasifikasi_bank, 0, "Reklasifikasi bagian lancar"},
             {"2.1.3.01", "Utang Jangka Pendek (Bagian Lancar Utang Bank)", 0, calc.reklasifikasi_bank, "Bagian lancar 1 thn"}},
            user.username
        );
        trans->execSqlSync("INSERT INTO tb_jurnal_penyesuaian (no_bukti, periode_id, tanggal, kode_ajp, jurnal_id, keterangan, is_asumsi, created_by) VALUES ('AJP-004', ?, '2026-11-30', 'BUNGA_REKLAS', ?, 'Bunga & Reklasifikasi', 1, ?)", periode.periode_id, j4, user.username);

        body["message"] = "AJP berhasil diposting ke Buku Besar.";
        cb(DbJournalService::jsonResponse(body, drogon::k201Created));
    } catch (const std::exception& ex) {
        trans->rollback();
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PelaporanController::closingPeriode(const drogon::HttpRequestPtr& req,
                                         std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::REPORT_FULL_ACCESS, user, errResp)) {
        cb(errResp); return;
    }
    auto periode = DbJournalService::getActivePeriode(db);
    if (periode.status == PeriodeStatus::CLOSED) {
        cb(DbJournalService::errorResponse(drogon::k409Conflict, "Periode sudah berstatus CLOSED."));
        return;
    }

    // 1. Cek keseimbangan Neraca Saldo Setelah Penyesuaian
    auto rows = computeTrialBalance(db, periode.periode_id, true, false);
    int64_t totDr = 0, totCr = 0;
    for (const auto& r : rows) {
        totDr += r.net_dr;
        totCr += r.net_cr;
    }
    if (totDr != totCr || totDr == 0) {
        cb(DbJournalService::errorResponse(drogon::k400BadRequest, "Neraca Saldo Setelah Penyesuaian tidak seimbang atau kosong. Penutupan buku dibatalkan."));
        return;
    }

    // 2. Susun Jurnal Penutup (nol-kan 4.x, 5.x, 6.x & Dividen 3.1.3.01 -> Saldo Laba 3.1.2.01)
    std::vector<JurnalLine> closeLines;
    int64_t netEffectOnRetained = 0;
    int64_t dividenAmt = 0;

    for (const auto& r : rows) {
        if (r.kategori == "PENDAPATAN" || r.kategori == "HPP" || r.kategori == "BEBAN") {
            if (r.net_cr > 0) {
                closeLines.push_back({r.kode_akun, r.nama_akun, r.net_cr, 0, "Tutup akun pendapatan/kontra"});
                netEffectOnRetained += r.net_cr;
            } else if (r.net_dr > 0) {
                closeLines.push_back({r.kode_akun, r.nama_akun, 0, r.net_dr, "Tutup akun beban/kontra"});
                netEffectOnRetained -= r.net_dr;
            }
        } else if (r.kode_akun == "3.1.3.01" && r.net_dr > 0) {
            dividenAmt = r.net_dr;
        }
    }

    if (netEffectOnRetained > 0) {
        closeLines.push_back({"3.1.2.01", "Saldo Laba", 0, netEffectOnRetained, "Transfer laba bersih periode berjalan ke Saldo Laba"});
    } else if (netEffectOnRetained < 0) {
        closeLines.push_back({"3.1.2.01", "Saldo Laba", -netEffectOnRetained, 0, "Transfer rugi bersih periode berjalan ke Saldo Laba"});
    }
    if (dividenAmt > 0) {
        closeLines.push_back({"3.1.2.01", "Saldo Laba", dividenAmt, 0, "Tutup Dividen ke Saldo Laba"});
        closeLines.push_back({"3.1.3.01", "Dividen", 0, dividenAmt, "Nol-kan akun Dividen"});
    }

    auto trans = db->newTransaction();
    try {
        int64_t jid = DbJournalService::postJournalInTx(
            trans, periode.periode_id, "2026-11-30", "CLS-001", "EVT_JURNAL_PENUTUP", "CLOSING", periode.periode_id,
            "Jurnal Penutup Akhir Periode 01 Sep - 30 Nov 2026", closeLines, user.username
        );

        trans->execSqlSync(
            "UPDATE tb_periode SET status_periode = 'CLOSED', closed_by = ?, closed_at = NOW() WHERE periode_id = ?",
            user.username, periode.periode_id
        );

        Json::Value snap;
        snap["nsd_total"] = static_cast<Json::Int64>(totDr);
        snap["laba_bersih"] = static_cast<Json::Int64>(netEffectOnRetained);
        snap["dividen"] = static_cast<Json::Int64>(dividenAmt);
        snap["saldo_laba_akhir"] = static_cast<Json::Int64>(netEffectOnRetained - dividenAmt);
        Json::StreamWriterBuilder wb;
        std::string snapStr = Json::writeString(wb, snap);

        trans->execSqlSync(
            "INSERT INTO tb_arsip_laporan (periode_id, jenis_laporan, snapshot_json, created_by) "
            "VALUES (?, 'CLOSING_SAK_EMKM', ?, ?)",
            periode.periode_id, snapStr, user.username
        );

        Json::Value body;
        body["ok"] = true;
        body["status_periode"] = "CLOSED";
        body["jurnal_id"] = static_cast<Json::Int64>(jid);
        body["laba_bersih"] = static_cast<Json::Int64>(netEffectOnRetained);
        body["saldo_laba_akhir"] = static_cast<Json::Int64>(netEffectOnRetained - dividenAmt);
        cb(DbJournalService::jsonResponse(body));
    } catch (const std::exception& ex) {
        trans->rollback();
        DbJournalService::logError(db, "CLOSING_PERIODE", ex.what(), "{}", user.user_id);
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, ex.what()));
    }
}

void PelaporanController::importKronologi(const drogon::HttpRequestPtr& req,
                                          std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::REPORT_FULL_ACCESS, user, errResp)) {
        cb(errResp); return;
    }

    auto res = service::KronologiImporter::importAll(db, user.username);
    if (!res.success) {
        cb(DbJournalService::errorResponse(drogon::k500InternalServerError, res.message));
        return;
    }
    Json::Value body;
    body["ok"] = true;
    body["journals_posted"] = res.journals_posted;
    body["message"] = res.message;
    cb(DbJournalService::jsonResponse(body));
}

void PelaporanController::listLogError(const drogon::HttpRequestPtr& req,
                                       std::function<void(const drogon::HttpResponsePtr&)>&& cb) {
    auto db = drogon::app().getDbClient();
    service::AuthUser user;
    drogon::HttpResponsePtr errResp;
    if (!DbJournalService::requirePermission(req, db, Permission::REPORT_FULL_ACCESS, user, errResp)) {
        cb(errResp); return;
    }

    auto res = db->execSqlSync(
        "SELECT log_id, modul, pesan_error, detail_json, CAST(created_at AS CHAR) AS created_at "
        "FROM tb_log_error ORDER BY log_id DESC LIMIT 100"
    );
    Json::Value arr(Json::arrayValue);
    for (const auto& r : res) {
        Json::Value o;
        o["log_id"] = static_cast<Json::Int64>(r["log_id"].as<int64_t>());
        o["modul"] = r["modul"].as<std::string>();
        o["pesan_error"] = r["pesan_error"].as<std::string>();
        o["detail_json"] = r["detail_json"].isNull() ? "{}" : r["detail_json"].as<std::string>();
        o["created_at"] = r["created_at"].as<std::string>();
        arr.append(o);
    }
    Json::Value body;
    body["ok"] = true;
    body["data"] = arr;
    cb(DbJournalService::jsonResponse(body));
}

} // namespace semesta::controllers
