#pragma once

#include "Types.hpp"
#include <string>
#include <vector>

namespace semesta::engine {

/**
 * @brief Engine inti logika akuntansi SAK EMKM PT. Semesta Berbicara.
 * Seluruh kalkulasi HPP (Selective, FIFO, Moving Average), pelunasan piutang/utang,
 * aging piutang, penyusutan/deplesi/amortisasi, dan validasi keseimbangan jurnal
 * berada di kelas ini dan bebas dari ketergantungan framework HTTP/DB.
 */
class AccountingEngine {
public:
    // --- Utilitas Tanggal & Parsing ---
    static int64_t daysFromCivil(int y, unsigned m, unsigned d);
    static bool parseDate(const std::string& isoDate, int& y, unsigned& m, unsigned& d);
    static int diffDays(const std::string& startIso, const std::string& endIso);
    static std::string addDays(const std::string& isoDate, int days);

    // --- Konversi Role & RBAC ---
    static Role parseRole(const std::string& roleCode);
    static std::string roleToString(Role role);
    static bool hasPermission(Role role, Permission perm);
    static PeriodeStatus parsePeriodeStatus(const std::string& status);
    static MetodeValuasi parseMetodeValuasi(const std::string& metode);

    // --- Validasi Jurnal ---
    static bool validateJurnalBalance(const std::vector<JurnalLine>& lines,
                                      int64_t& outDebit,
                                      int64_t& outKredit,
                                      std::string& outError);

    // --- 8.1 Modul Valuasi Persediaan & HPP (Gambar 7) ---
    static HppResult hitungHppPersediaan(
        Role role,
        PeriodeStatus periodeStatus,
        int64_t skuId,
        MetodeValuasi metode,
        int qtyJual,
        const std::string& batchSeri,
        const std::vector<StockLayer>& layers,
        int64_t movAvgTotalNilai = 0,
        int movAvgTotalQty = 0
    );

    // Pembaruan rata-rata tertimbang saat pembelian (melengkapi celah flowchart Moving Average)
    static int64_t hitungMovingAvgSetelahBeli(
        int64_t nilaiLama,
        int qtyLama,
        int64_t nilaiBeli,
        int qtyBeli
    );

    // --- 8.2 Modul Pelunasan Piutang (Gambar 8) ---
    static PelunasanPiutangResult prosesPelunasanPiutang(
        Role role,
        PeriodeStatus periodeStatus,
        const std::string& fakturStatus,
        const std::string& termin,
        const std::string& tglFaktur,
        const std::string& tglJatuhTempo,
        const std::string& tglBayar,
        int64_t sisaAr,
        int64_t nominalBayar
    );

    // --- Pelunasan Utang Dagang (BKK - Gambar 1) ---
    static PelunasanUtangResult prosesPelunasanUtang(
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
        bool isTunaiSeketika = false,
        bool izinkanDiskonTunai = false
    );

    // --- 8.4 Aging Piutang & Cadangan Kerugian Piutang ---
    static AgingSummary hitungAgingPiutang(
        const std::vector<OpenInvoice>& openInvoices,
        const std::string& tglLaporan
    );

    // --- Kalkulator Oportunitas Diskon 2/10, n/30 (Bab 7.2) ---
    static OportunitasDiskonResult hitungOportunitasDiskon(
        double diskonPct,
        int discountDays,
        int netDays,
        double biayaModalTahunanPct
    );

    // --- 7.5 Perhitungan AJP Akhir Periode ---
    static AjpCalculation hitungAjpAkhirPeriode(const AjpParams& params);
};

} // namespace semesta::engine

