export function DashboardPage() {
  return (
    <div className="rounded-2xl overflow-hidden border shadow-sm">
      {/* Banner Header Biru */}
      <div className="bg-gradient-to-br from-[#0058cf] via-[#0066e6] to-[#0047b3] px-6 py-5 sm:px-8 sm:py-6 text-white">
        <h1 className="text-2xl sm:text-3xl font-extrabold tracking-tight">
          Tentang PT RUPA TAPAK
        </h1>
        <p className="text-xs sm:text-sm text-blue-100 mt-1">
          Laporan Proses Bisnis &amp; Sistem Informasi Akuntansi EMKM • Periode 01 September – 30 November 2026
        </p>
      </div>

      {/* Ringkasan Inti Profil & Kebijakan (muat 1 layar tanpa scroll) */}
      <div className="bg-[#f4f5f0] dark:bg-slate-900/80 px-6 py-5 sm:px-8 sm:py-6 text-slate-800 dark:text-slate-200 space-y-4">
        <div className="space-y-3 text-sm leading-relaxed">
          <p>
            <strong>PT RUPA TAPAK</strong> merupakan entitas EMKM yang bergerak di bidang perdagangan
            ritel dan grosir sepatu kulit, sepatu sekolah, sandal harian, tas, serta peralatan
            sekolah, dipadukan dengan jasa reparasi sepatu dan bordir atribut sekolah.
          </p>
          <p>
            Didirikan pada <strong>01 September 2026</strong> dengan modal awal{" "}
            <strong>Rp 800.000.000</strong> di <strong>Jl. Merapi Raya No. 45, Surakarta</strong>{" "}
            beserta 1 gudang distribusi cabang yang mengelola 20 SKU produk dari 20 mitra pemasok
            dalam sistem akuntansi berbasis website yang terintegrasi.
          </p>
        </div>

        <div className="grid sm:grid-cols-2 gap-3 pt-2 border-t border-slate-300/70 dark:border-slate-700/70 text-xs sm:text-[13px] leading-relaxed">
          <div className="rounded-xl bg-white/75 dark:bg-slate-800/60 border border-slate-200/80 dark:border-slate-700/60 p-3.5">
            <div className="font-bold text-slate-900 dark:text-white mb-1">Basis &amp; Entitas</div>
            <p className="text-slate-600 dark:text-slate-300">
              Basis akrual berpedoman pada SAK EMKM, pelaporan Rupiah (Rp), dan berstatus Non-PKP
              (tanpa pemungutan PPN).
            </p>
          </div>
          <div className="rounded-xl bg-white/75 dark:bg-slate-800/60 border border-slate-200/80 dark:border-slate-700/60 p-3.5">
            <div className="font-bold text-slate-900 dark:text-white mb-1">Metode Persediaan</div>
            <p className="text-slate-600 dark:text-slate-300">
              Sistem perpetual dengan <em>Selective Costing</em> (sepatu kulit), <em>FIFO</em>{" "}
              (sepatu sekolah &amp; sandal), dan <em>Moving Average</em> (tas &amp; alat sekolah).
            </p>
          </div>
          <div className="rounded-xl bg-white/75 dark:bg-slate-800/60 border border-slate-200/80 dark:border-slate-700/60 p-3.5">
            <div className="font-bold text-slate-900 dark:text-white mb-1">Kas &amp; Pembayaran</div>
            <p className="text-slate-600 dark:text-slate-300">
              Transaksi &gt; Rp 750.000 via Kas dan Bank (BKK/BKM); operasional kecil via Kas
              Kecil <em>imprest</em> Rp 5.000.000.
            </p>
          </div>
          <div className="rounded-xl bg-white/75 dark:bg-slate-800/60 border border-slate-200/80 dark:border-slate-700/60 p-3.5">
            <div className="font-bold text-slate-900 dark:text-white mb-1">Piutang &amp; Aset Tetap</div>
            <p className="text-slate-600 dark:text-slate-300">
              Termin 2/10, n/30 (denda 1,5%, aging 1% &amp; 2,6%); penyusutan Garis Lurus, Jam
              Pemakaian, &amp; Saldo Menurun Ganda.
            </p>
          </div>
        </div>
      </div>
    </div>
  )
}
