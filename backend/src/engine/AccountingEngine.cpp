#include "engine/AccountingEngine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace semesta::engine {

// Howard Hinnant civil-from-days / days-from-civil (zona waktu netral)
int64_t AccountingEngine::daysFromCivil(int y, unsigned m, unsigned d) {
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(doe) - 719468;
}

static void civilFromDays(int64_t z, int& y, unsigned& m, unsigned& d) {
    z += 719468;
    const int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    const unsigned doe = static_cast<unsigned>(z - era * 146097);
    const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = static_cast<int>(yoe) + static_cast<int>(era) * 400;
    const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const unsigned mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    y += (m <= 2);
}

bool AccountingEngine::parseDate(const std::string& isoDate, int& y, unsigned& m, unsigned& d) {
    if (isoDate.size() < 10) return false;
    int yy = 0;
    unsigned mm = 0, dd = 0;
    if (std::sscanf(isoDate.substr(0, 10).c_str(), "%d-%u-%u", &yy, &mm, &dd) != 3) {
        return false;
    }
    if (mm < 1 || mm > 12 || dd < 1 || dd > 31) return false;
    y = yy;
    m = mm;
    d = dd;
    return true;
}

int AccountingEngine::diffDays(const std::string& startIso, const std::string& endIso) {
    int y1 = 0, y2 = 0;
    unsigned m1 = 0, d1 = 0, m2 = 0, d2 = 0;
    if (!parseDate(startIso, y1, m1, d1) || !parseDate(endIso, y2, m2, d2)) {
        return 0;
    }
    return static_cast<int>(daysFromCivil(y2, m2, d2) - daysFromCivil(y1, m1, d1));
}

std::string AccountingEngine::addDays(const std::string& isoDate, int days) {
    int y = 0;
    unsigned m = 0, d = 0;
    if (!parseDate(isoDate, y, m, d)) return isoDate;
    int64_t z = daysFromCivil(y, m, d) + days;
    int ny = 0;
    unsigned nm = 0, nd = 0;
    civilFromDays(z, ny, nm, nd);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%04d-%02u-%02u", ny, nm, nd);
    return std::string(buf);
}

Role AccountingEngine::parseRole(const std::string& roleCode) {
    if (roleCode == "ROLE_PURCH") return Role::PURCH;
    if (roleCode == "ROLE_SALES") return Role::SALES;
    if (roleCode == "ROLE_WH") return Role::WH;
    if (roleCode == "ROLE_CASHIER") return Role::CASHIER;
    if (roleCode == "ROLE_ACC") return Role::ACC;
    if (roleCode == "ROLE_HR") return Role::HR;
    return Role::UNKNOWN;
}

std::string AccountingEngine::roleToString(Role role) {
    switch (role) {
        case Role::PURCH: return "ROLE_PURCH";
        case Role::SALES: return "ROLE_SALES";
        case Role::WH: return "ROLE_WH";
        case Role::CASHIER: return "ROLE_CASHIER";
        case Role::ACC: return "ROLE_ACC";
        case Role::HR: return "ROLE_HR";
        default: return "UNKNOWN";
    }
}

bool AccountingEngine::hasPermission(Role role, Permission perm) {
    switch (role) {
        case Role::PURCH:
            return perm == Permission::PURCH_CREATE_READ ||
                   perm == Permission::AR_READ ||
                   perm == Permission::STOCK_READ_ROP;
        case Role::SALES:
            return perm == Permission::SALES_CREATE_SO ||
                   perm == Permission::AR_READ ||
                   perm == Permission::STOCK_CREATE_SPK;
        case Role::WH:
            return perm == Permission::PURCH_APPROVE_LPB ||
                   perm == Permission::SALES_APPROVE_SJ ||
                   perm == Permission::STOCK_READ_ROP ||
                   perm == Permission::STOCK_CREATE_SPK ||
                   perm == Permission::STOCK_UPDATE_OPNAME;
        case Role::CASHIER:
            return perm == Permission::PURCH_EXECUTE_BKK ||
                   perm == Permission::SALES_CREATE_CASH ||
                   perm == Permission::AR_READ ||
                   perm == Permission::AR_CREATE_BKM ||
                   perm == Permission::PAYROLL_POST_JURNAL;
        case Role::ACC:
            return perm == Permission::PURCH_CREATE_READ ||
                   perm == Permission::SALES_CREATE_SO ||
                   perm == Permission::AR_READ ||
                   perm == Permission::AR_APPROVE_HAPUS ||
                   perm == Permission::STOCK_READ_ROP ||
                   perm == Permission::STOCK_APPROVE_OPNAME ||
                   perm == Permission::PAYROLL_POST_JURNAL ||
                   perm == Permission::REPORT_FULL_ACCESS;
        case Role::HR:
            return perm == Permission::PAYROLL_INPUT_JAM;
        default:
            return false;
    }
}

PeriodeStatus AccountingEngine::parsePeriodeStatus(const std::string& status) {
    return (status == "CLOSED") ? PeriodeStatus::CLOSED : PeriodeStatus::OPEN;
}

MetodeValuasi AccountingEngine::parseMetodeValuasi(const std::string& metode) {
    if (metode == "SELECTIVE") return MetodeValuasi::SELECTIVE;
    if (metode == "FIFO") return MetodeValuasi::FIFO;
    return MetodeValuasi::MOVING_AVERAGE;
}

bool AccountingEngine::validateJurnalBalance(const std::vector<JurnalLine>& lines,
                                             int64_t& outDebit,
                                             int64_t& outKredit,
                                             std::string& outError) {
    outDebit = 0;
    outKredit = 0;
    if (lines.empty()) {
        outError = "Jurnal tidak boleh kosong.";
        return false;
    }
    for (const auto& line : lines) {
        if (line.kode_akun.empty()) {
            outError = "Kode akun tidak boleh kosong.";
            return false;
        }
        if (line.debit < 0 || line.kredit < 0) {
            outError = "Nilai debit dan kredit tidak boleh negatif.";
            return false;
        }
        if (line.debit == 0 && line.kredit == 0) {
            outError = "Baris jurnal harus memiliki nilai debit atau kredit lebih dari 0.";
            return false;
        }
        outDebit += line.debit;
        outKredit += line.kredit;
    }
    if (outDebit <= 0 || outDebit != outKredit) {
        std::ostringstream oss;
        oss << "Jurnal tidak seimbang: Total Debit (" << outDebit
            << ") != Total Kredit (" << outKredit << ").";
        outError = oss.str();
        return false;
    }
    return true;
}

HppResult AccountingEngine::hitungHppPersediaan(
    Role role,
    PeriodeStatus periodeStatus,
    int64_t skuId,
    MetodeValuasi metode,
    int qtyJual,
    const std::string& batchSeri,
    const std::vector<StockLayer>& layers,
    int64_t movAvgTotalNilai,
    int movAvgTotalQty
) {
    HppResult res;

    // 1. Validasi role & periode
    const bool roleAllowed = (role == Role::SALES || role == Role::CASHIER || role == Role::WH);
    if (!roleAllowed) {
        res.http_status = 403;
        res.message = "Role tidak memiliki otoritas untuk transaksi keluar persediaan / HPP.";
        return res;
    }
    if (periodeStatus == PeriodeStatus::CLOSED) {
        res.http_status = 403;
        res.message = "Periode akuntansi sudah CLOSED. Transaksi ditolak.";
        return res;
    }
    if (qtyJual <= 0) {
        res.http_status = 400;
        res.message = "Kuantitas jual harus lebih besar dari 0.";
        return res;
    }

    // Salin layer agar aman dimutasi
    res.updated_layers = layers;
    int totalTersedia = 0;
    for (const auto& l : res.updated_layers) {
        if (l.sku_id == skuId && l.qty_sisa > 0) {
            totalTersedia += l.qty_sisa;
        }
    }

    if (metode == MetodeValuasi::MOVING_AVERAGE && movAvgTotalQty > totalTersedia) {
        totalTersedia = movAvgTotalQty;
    }

    if (totalTersedia < qtyJual) {
        res.http_status = 400;
        res.message = "Stok tidak mencukupi untuk kuantitas yang dijual.";
        return res;
    }

    // 2. Cabang metode valuasi persediaan (Gambar 7)
    if (metode == MetodeValuasi::SELECTIVE) {
        bool found = false;
        for (auto& l : res.updated_layers) {
            if (l.sku_id != skuId || l.qty_sisa <= 0) continue;
            if (!batchSeri.empty() && l.batch_seri != batchSeri) continue;
            if (l.qty_sisa >= qtyJual) {
                l.qty_sisa -= qtyJual;
                res.total_hpp = static_cast<int64_t>(qtyJual) * l.harga_pokok;
                res.unit_hpp_avg = l.harga_pokok;
                res.consumed.push_back({l.layer_id, qtyJual, l.harga_pokok, l.batch_seri});
                found = true;
                break;
            }
        }
        if (!found) {
            res.http_status = 400;
            res.message = "Batch/seri tidak ditemukan atau stok batch Selective Costing tidak mencukupi.";
            return res;
        }
    } else if (metode == MetodeValuasi::MOVING_AVERAGE) {
        int qtyPool = 0;
        int64_t nilaiPool = 0;
        for (const auto& l : res.updated_layers) {
            if (l.sku_id == skuId && l.qty_sisa > 0) {
                qtyPool += l.qty_sisa;
                nilaiPool += static_cast<int64_t>(l.qty_sisa) * l.harga_pokok;
            }
        }
        if (movAvgTotalQty > 0 && movAvgTotalNilai > 0) {
            qtyPool = movAvgTotalQty;
            nilaiPool = movAvgTotalNilai;
        }
        if (qtyPool < qtyJual || qtyPool <= 0) {
            res.http_status = 400;
            res.message = "Saldo Moving Average tidak mencukupi.";
            return res;
        }
        double avgUnit = static_cast<double>(nilaiPool) / static_cast<double>(qtyPool);
        res.unit_hpp_avg = static_cast<int64_t>(std::llround(avgUnit));
        res.total_hpp = static_cast<int64_t>(std::llround(avgUnit * static_cast<double>(qtyJual)));

        // Kurangi qty_sisa pada layer secara berurutan agar sinkron
        int sisa = qtyJual;
        for (auto& l : res.updated_layers) {
            if (l.sku_id != skuId || l.qty_sisa <= 0) continue;
            if (sisa == 0) break;
            int ambil = std::min(l.qty_sisa, sisa);
            l.qty_sisa -= ambil;
            sisa -= ambil;
            res.consumed.push_back({l.layer_id, ambil, res.unit_hpp_avg, l.batch_seri});
        }
    } else {
        // FIFO (1.1.3.02): urutkan layer terlama ASC
        std::vector<size_t> idxs;
        for (size_t i = 0; i < res.updated_layers.size(); ++i) {
            if (res.updated_layers[i].sku_id == skuId && res.updated_layers[i].qty_sisa > 0) {
                idxs.push_back(i);
            }
        }
        std::sort(idxs.begin(), idxs.end(), [&](size_t a, size_t b) {
            if (res.updated_layers[a].tgl_masuk != res.updated_layers[b].tgl_masuk) {
                return res.updated_layers[a].tgl_masuk < res.updated_layers[b].tgl_masuk;
            }
            return res.updated_layers[a].layer_id < res.updated_layers[b].layer_id;
        });

        int sisaJual = qtyJual;
        size_t pos = 0;
        while (sisaJual > 0 && pos < idxs.size()) {
            auto& layer = res.updated_layers[idxs[pos]];
            if (layer.qty_sisa >= sisaJual) {
                res.total_hpp += static_cast<int64_t>(sisaJual) * layer.harga_pokok;
                res.consumed.push_back({layer.layer_id, sisaJual, layer.harga_pokok, layer.batch_seri});
                layer.qty_sisa -= sisaJual;
                sisaJual = 0;
            } else {
                res.total_hpp += static_cast<int64_t>(layer.qty_sisa) * layer.harga_pokok;
                res.consumed.push_back({layer.layer_id, layer.qty_sisa, layer.harga_pokok, layer.batch_seri});
                sisaJual -= layer.qty_sisa;
                layer.qty_sisa = 0;
            }
            ++pos;
        }
        if (sisaJual > 0) {
            res.http_status = 400;
            res.message = "Stok layer FIFO tidak mencukupi.";
            return res;
        }
        res.unit_hpp_avg = res.total_hpp / qtyJual;
    }

    res.success = true;
    res.http_status = 201;
    res.message = "Kalkulasi HPP berhasil.";
    return res;
}

int64_t AccountingEngine::hitungMovingAvgSetelahBeli(
    int64_t nilaiLama,
    int qtyLama,
    int64_t nilaiBeli,
    int qtyBeli
) {
    int totalQty = qtyLama + qtyBeli;
    if (totalQty <= 0) return 0;
    return static_cast<int64_t>(std::llround(
        static_cast<double>(nilaiLama + nilaiBeli) / static_cast<double>(totalQty)
    ));
}

PelunasanPiutangResult AccountingEngine::prosesPelunasanPiutang(
    Role role,
    PeriodeStatus periodeStatus,
    const std::string& fakturStatus,
    const std::string& termin,
    const std::string& tglFaktur,
    const std::string& tglJatuhTempo,
    const std::string& tglBayar,
    int64_t sisaAr,
    int64_t nominalBayar
) {
    PelunasanPiutangResult res;

    // 1. Validasi (Gambar 8)
    if (role != Role::CASHIER) {
        res.http_status = 403;
        res.message = "Hanya ROLE_CASHIER (Kasir & Piutang) yang berwenang mencatat BKM pelunasan piutang.";
        return res;
    }
    if (periodeStatus == PeriodeStatus::CLOSED) {
        res.http_status = 403;
        res.message = "Periode akuntansi sudah CLOSED. Pelunasan ditolak.";
        return res;
    }
    if (fakturStatus == "LUNAS" || sisaAr <= 0) {
        res.http_status = 409;
        res.message = "Faktur sudah berstatus LUNAS.";
        return res;
    }
    if (nominalBayar <= 0 || nominalBayar > sisaAr) {
        res.http_status = 400;
        res.message = "Nominal pembayaran tidak valid (harus > 0 dan <= sisa piutang).";
        return res;
    }

    // 2. Hitung selisih hari terhadap faktur dan jatuh tempo
    res.selisih_hari = diffDays(tglFaktur, tglBayar);
    res.hari_terlambat = diffDays(tglJatuhTempo, tglBayar);
    res.pokok_bayar = nominalBayar;

    const bool isPelunasanPenuh = (nominalBayar == sisaAr);
    const bool terminDiskon = (termin.find("2/10") != std::string::npos);

    if (terminDiskon && res.selisih_hari >= 0 && res.selisih_hari <= 10 && isPelunasanPenuh) {
        // Cabang Diskon 2% (EVT_BKM_DISKON)
        res.diskon = static_cast<int64_t>(std::llround(0.02 * static_cast<double>(sisaAr)));
        res.kas_diterima = sisaAr - res.diskon;
        res.sisa_ar_baru = 0;
        res.kode_event = "EVT_BKM_DISKON";

        res.jurnal.push_back({"1.1.1.01", "Kas dan Bank", res.kas_diterima, 0, "Penerimaan kas pelunasan piutang (diskon 2%)"});
        res.jurnal.push_back({"4.1.3.02", "Diskon Penjualan", res.diskon, 0, "Potongan penjualan 2/10"});
        res.jurnal.push_back({"1.1.2.01", "Piutang Dagang", 0, sisaAr, "Pelunasan penuh piutang dagang"});
    } else if (res.hari_terlambat > 0) {
        // Cabang Denda Keterlambatan 1,5% dari pokok terlambat dibayar (EVT_BKM_DENDA)
        res.denda = static_cast<int64_t>(std::llround(0.015 * static_cast<double>(nominalBayar)));
        res.kas_diterima = nominalBayar + res.denda;
        res.sisa_ar_baru = sisaAr - nominalBayar;
        res.kode_event = "EVT_BKM_DENDA";

        res.jurnal.push_back({"1.1.1.01", "Kas dan Bank", res.kas_diterima, 0, "Penerimaan kas + denda keterlambatan 1,5%"});
        res.jurnal.push_back({"1.1.2.01", "Piutang Dagang", 0, nominalBayar, "Pelunasan pokok piutang"});
        res.jurnal.push_back({"4.2.1.01", "Pendapatan Denda Keterlambatan", 0, res.denda, "Denda keterlambatan 1,5%"});
    } else {
        // Cabang Pelunasan Penuh/Sebagian tanpa diskon & tanpa denda
        res.kas_diterima = nominalBayar;
        res.sisa_ar_baru = sisaAr - nominalBayar;
        res.kode_event = (res.sisa_ar_baru == 0) ? "EVT_BKM_NORMAL" : "EVT_BKM_PARSIAL";

        res.jurnal.push_back({"1.1.1.01", "Kas dan Bank", res.kas_diterima, 0, "Penerimaan kas pelunasan piutang"});
        res.jurnal.push_back({"1.1.2.01", "Piutang Dagang", 0, nominalBayar, "Pengurangan piutang dagang"});
    }

    res.status_baru = (res.sisa_ar_baru == 0) ? "LUNAS" : "PARSIAL";

    int64_t totDr = 0, totCr = 0;
    std::string err;
    if (!validateJurnalBalance(res.jurnal, totDr, totCr, err)) {
        res.http_status = 500;
        res.message = err;
        return res;
    }

    res.success = true;
    res.http_status = 201;
    res.message = "Pelunasan piutang berhasil diproses.";
    return res;
}

PelunasanUtangResult AccountingEngine::prosesPelunasanUtang(
    Role role,
    PeriodeStatus periodeStatus,
    const std::string& statusDok,
    const std::string& termin,
    const std::string& tglFaktur,
    const std::string& tglJatuhTempo,
    const std::string& tglBayar,
    int64_t sisaAp,
    int64_t nominalBayar,
    int64_t dendaKontrakManual,
    const std::string& kodeAkunPersediaan,
    bool isTunaiSeketika,
    bool izinkanDiskonTunai
) {
    PelunasanUtangResult res;

    if (role != Role::CASHIER) {
        res.http_status = 403;
        res.message = "Hanya ROLE_CASHIER yang berwenang mengeksekusi BKK pelunasan utang.";
        return res;
    }
    if (periodeStatus == PeriodeStatus::CLOSED) {
        res.http_status = 403;
        res.message = "Periode akuntansi sudah CLOSED.";
        return res;
    }
    if (statusDok == "DIBAYAR" || sisaAp <= 0) {
        res.http_status = 409;
        res.message = "Utang faktur sudah DIBAYAR lunas.";
        return res;
    }
    if (statusDok == "TERBUKA") {
        res.http_status = 400;
        res.message = "Faktur belum diverifikasi 3-way match (status harus DITERIMA).";
        return res;
    }
    if (nominalBayar <= 0 || nominalBayar > sisaAp) {
        res.http_status = 400;
        res.message = "Nominal pembayaran utang tidak valid.";
        return res;
    }

    res.selisih_hari = diffDays(tglFaktur, tglBayar);
    res.hari_terlambat = diffDays(tglJatuhTempo, tglBayar);
    res.pokok_bayar = nominalBayar;

    const bool isPelunasanPenuh = (nominalBayar == sisaAp);
    const bool terminDiskon = (termin.find("2/10") != std::string::npos);
    const bool bolehDiskon = terminDiskon && res.selisih_hari >= 0 && res.selisih_hari <= 10 &&
                             isPelunasanPenuh && (!isTunaiSeketika || izinkanDiskonTunai);

    if (bolehDiskon) {
        res.diskon = static_cast<int64_t>(std::llround(0.02 * static_cast<double>(sisaAp)));
        res.kas_dibayar = sisaAp - res.diskon;
        res.sisa_ap_baru = 0;
        res.kode_event = "EVT_BKK_UTANG_DISKON";

        std::string akunPers = kodeAkunPersediaan.empty() ? "1.1.3.01" : kodeAkunPersediaan;
        res.jurnal.push_back({"2.1.1.01", "Utang Dagang", sisaAp, 0, "Pelunasan penuh utang dagang dalam masa diskon"});
        res.jurnal.push_back({akunPers, "Persediaan", 0, res.diskon, "Diskon pembelian 2% pengurang nilai persediaan"});
        res.jurnal.push_back({"1.1.1.01", "Kas dan Bank", 0, res.kas_dibayar, "Pengeluaran kas pelunasan utang"});
    } else if (res.hari_terlambat > 0 && dendaKontrakManual > 0) {
        res.denda = dendaKontrakManual;
        res.kas_dibayar = nominalBayar + res.denda;
        res.sisa_ap_baru = sisaAp - nominalBayar;
        res.kode_event = "EVT_BKK_UTANG_DENDA";

        res.jurnal.push_back({"2.1.1.01", "Utang Dagang", nominalBayar, 0, "Pelunasan pokok utang dagang"});
        res.jurnal.push_back({"6.2.2.01", "Beban Denda Keterlambatan", res.denda, 0, "Denda keterlambatan sesuai kontrak pemasok"});
        res.jurnal.push_back({"1.1.1.01", "Kas dan Bank", 0, res.kas_dibayar, "Pengeluaran kas + denda"});
    } else {
        res.kas_dibayar = nominalBayar;
        res.sisa_ap_baru = sisaAp - nominalBayar;
        res.kode_event = "EVT_BKK_UTANG";

        res.jurnal.push_back({"2.1.1.01", "Utang Dagang", nominalBayar, 0, "Pelunasan utang dagang"});
        res.jurnal.push_back({"1.1.1.01", "Kas dan Bank", 0, res.kas_dibayar, "Pengeluaran kas pelunasan utang"});
    }

    res.status_baru = (res.sisa_ap_baru == 0) ? "DIBAYAR" : "DITERIMA";
    res.success = true;
    res.http_status = 201;
    res.message = "Pelunasan utang berhasil diproses.";
    return res;
}

AgingSummary AccountingEngine::hitungAgingPiutang(
    const std::vector<OpenInvoice>& openInvoices,
    const std::string& tglLaporan
) {
    AgingSummary sum;
    for (const auto& inv : openInvoices) {
        if (inv.sisa_piutang <= 0) continue;
        int hariTelat = diffDays(inv.jatuh_tempo, tglLaporan);
        AgingBucketItem item;
        item.no_faktur = inv.no_faktur;
        item.customer = inv.kode_customer + " - " + inv.nama_customer;
        item.tanggal = inv.tanggal;
        item.jatuh_tempo = inv.jatuh_tempo;
        item.hari_terlambat = hariTelat;
        item.sisa_piutang = inv.sisa_piutang;

        if (hariTelat <= 0) {
            item.kategori = "Belum Jatuh Tempo";
            item.tarif_pct = 1.0;
            item.cadangan = static_cast<int64_t>(std::llround(0.01 * static_cast<double>(inv.sisa_piutang)));
            sum.total_belum_jt += inv.sisa_piutang;
            sum.cadangan_belum_jt += item.cadangan;
        } else if (hariTelat <= 30) {
            item.kategori = "Menunggak 1-30 Hari";
            item.tarif_pct = 2.6;
            item.cadangan = static_cast<int64_t>(std::llround(0.026 * static_cast<double>(inv.sisa_piutang)));
            sum.total_menunggak_1_30 += inv.sisa_piutang;
            sum.cadangan_menunggak += item.cadangan;
        } else {
            item.kategori = "Menunggak > 30 Hari";
            item.tarif_pct = 2.6;
            item.cadangan = static_cast<int64_t>(std::llround(0.026 * static_cast<double>(inv.sisa_piutang)));
            sum.total_menunggak_gt_30 += inv.sisa_piutang;
            sum.cadangan_menunggak += item.cadangan;
        }
        sum.total_piutang += inv.sisa_piutang;
        sum.items.push_back(item);
    }
    // Hitung cadangan kolektif dari total bucket agar tidak terjadi selisih pembulatan per faktur
    sum.cadangan_belum_jt = static_cast<int64_t>(std::llround(0.01 * static_cast<double>(sum.total_belum_jt)));
    sum.cadangan_menunggak = static_cast<int64_t>(std::llround(0.026 * static_cast<double>(sum.total_menunggak_1_30 + sum.total_menunggak_gt_30)));
    sum.total_cadangan = sum.cadangan_belum_jt + sum.cadangan_menunggak;
    return sum;
}

OportunitasDiskonResult AccountingEngine::hitungOportunitasDiskon(
    double diskonPct,
    int discountDays,
    int netDays,
    double biayaModalTahunanPct
) {
    OportunitasDiskonResult r;
    r.diskon_pct = diskonPct;
    r.discount_days = discountDays;
    r.net_days = netDays;
    r.biaya_modal_pct = biayaModalTahunanPct;

    int selisihHari = std::max(1, netDays - discountDays);
    double faktor = diskonPct / (100.0 - diskonPct);
    r.biaya_efektif_360_pct = faktor * (360.0 / static_cast<double>(selisihHari)) * 100.0;
    r.biaya_efektif_365_pct = faktor * (365.0 / static_cast<double>(selisihHari)) * 100.0;

    if (r.biaya_efektif_360_pct > biayaModalTahunanPct) {
        r.ambil_diskon = true;
        r.rekomendasi = "AMBIL DISKON: Biaya efektif tahunan (" +
            std::to_string(static_cast<int>(std::llround(r.biaya_efektif_360_pct * 10.0)) / 10.0).substr(0, 4) +
            "%) lebih tinggi daripada biaya modal (" +
            std::to_string(static_cast<int>(std::llround(biayaModalTahunanPct * 10.0)) / 10.0).substr(0, 4) +
            "%). Membayar dalam masa diskon sangat menguntungkan.";
    } else {
        r.ambil_diskon = false;
        r.rekomendasi = "BAYAR SAAT JATUH TEMPO: Biaya efektif tahunan lebih rendah daripada biaya modal.";
    }
    return r;
}

AjpCalculation AccountingEngine::hitungAjpAkhirPeriode(const AjpParams& p) {
    AjpCalculation c;
    // Gedung: garis lurus (cost - residu) / umur * (3/12)
    c.depresiasi_gedung = static_cast<int64_t>(std::llround(
        static_cast<double>(p.gedung_cost - p.gedung_residu) / p.gedung_umur_thn * (static_cast<double>(p.periode_bulan) / 12.0)
    ));
    // Peralatan & Mesin: jam pemakaian (dasar - residu) / kapasitas * jam_pakai
    c.depresiasi_mesin = static_cast<int64_t>(std::llround(
        static_cast<double>(p.dasar_penyusutan_mesin - p.residu_mesin) / p.kapasitas_mesin_jam * p.jam_mesin_pakai
    ));
    // Kendaraan: saldo menurun ganda (2 / umur) * cost * (3/12)
    c.depresiasi_kendaraan = static_cast<int64_t>(std::llround(
        static_cast<double>(p.kendaraan_cost) * (2.0 / p.kendaraan_umur_thn) * (static_cast<double>(p.periode_bulan) / 12.0)
    ));
    c.total_depresiasi = c.depresiasi_gedung + c.depresiasi_mesin + c.depresiasi_kendaraan;

    // SDA: unit produksi
    c.deplesi_sda = static_cast<int64_t>(std::llround(
        static_cast<double>(p.sda_cost) / p.sda_kapasitas_kg * p.sda_realisasi_kg
    ));
    // Merek & Lisensi: amortisasi garis lurus
    c.amortisasi_merek = static_cast<int64_t>(std::llround(
        static_cast<double>(p.merek_cost) / p.merek_umur_thn * (static_cast<double>(p.periode_bulan) / 12.0)
    ));
    // Asuransi dibayar di muka
    c.beban_asuransi = static_cast<int64_t>(std::llround(
        static_cast<double>(p.asuransi_premi) / p.asuransi_bulan_total * p.periode_bulan
    ));
    // Bunga Bank (12%/thn 3 bln) + Obligasi (9%/thn 2 bln)
    c.beban_bunga_bank = static_cast<int64_t>(std::llround(
        static_cast<double>(p.utang_bank_pokok) * (p.bunga_bank_pct / 100.0) * (static_cast<double>(p.periode_bulan) / 12.0)
    ));
    c.beban_bunga_obligasi = static_cast<int64_t>(std::llround(
        static_cast<double>(p.utang_obligasi_pokok) * (p.bunga_obligasi_pct / 100.0) * (static_cast<double>(p.obligasi_bulan) / 12.0)
    ));
    c.total_beban_bunga = c.beban_bunga_bank + c.beban_bunga_obligasi;
    c.reklasifikasi_bank = p.reklasifikasi_utang_bank;
    return c;
}

} // namespace semesta::engine

