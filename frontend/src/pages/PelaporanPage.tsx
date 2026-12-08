import React, { useEffect, useMemo, useState } from "react"
import { apiFetch } from "@/lib/api"
import { useAuth } from "@/context/AuthContext"
import { formatRp, formatTgl } from "@/lib/utils"
import {
  Badge,
  Button,
  Card,
  CardContent,
  CardHeader,
  CardTitle,
  ConfirmDialog,
  Input,
  SearchInput,
  Select,
} from "@/components/ui"
import { JournalPreview } from "@/components/JournalPreview"
import { Printer, Lock, CheckCircle2, AlertTriangle } from "lucide-react"

export function PelaporanPage() {
  const { user, periode, refreshMe, toast } = useAuth()
  const [tab, setTab] = useState<"sak" | "calk" | "nsd" | "bb" | "jurnal" | "closing">("sak")
  const [lap, setLap] = useState<any>(null)
  const [nsd, setNsd] = useState<any>(null)
  const [nsdMode, setNsdMode] = useState("setelah_ajp")
  const [bb, setBb] = useState<any[]>([])
  const [bbAkun, setBbAkun] = useState("1.1.1.01")
  const [akunList, setAkunList] = useState<any[]>([])
  const [jurnal, setJurnal] = useState<any>(null)
  const [jurnalSearch, setJurnalSearch] = useState("")
  const [jurnalSumber, setJurnalSumber] = useState("ALL")
  const [ajpPreview, setAjpPreview] = useState<any>(null)
  const [confirmClose, setConfirmClose] = useState(false)

  // Pendanaan
  const [danaJenis, setDanaJenis] = useState("SAHAM_TAMBAHAN")
  const [danaNominal, setDanaNominal] = useState(10000000)
  const [danaTgl, setDanaTgl] = useState("2026-11-29")
  const [danaKet, setDanaKet] = useState("Setoran modal tambahan investor")

  const loadReports = async () => {
    try {
      const [lk, ns, ak, jr] = await Promise.all([
        apiFetch("/api/pelaporan/laporan-keuangan"),
        apiFetch(`/api/pelaporan/neraca-saldo?mode=${nsdMode}`),
        apiFetch("/api/master/akun"),
        apiFetch("/api/pelaporan/jurnal"),
      ])
      setLap(lk)
      setNsd(ns)
      setAkunList(ak.data || [])
      setJurnal(jr)
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  const loadBb = async (kode = bbAkun) => {
    try {
      const res = await apiFetch(`/api/pelaporan/buku-besar?kode_akun=${encodeURIComponent(kode)}`)
      setBb(res.data || [])
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  useEffect(() => {
    loadReports()
  }, [nsdMode])

  useEffect(() => {
    loadBb(bbAkun)
  }, [bbAkun])

  const filteredJurnal = useMemo(() => {
    if (!jurnal?.data) return []
    const q = jurnalSearch.toLowerCase()
    return jurnal.data.filter((j: any) => {
      if (jurnalSumber !== "ALL" && j.sumber !== jurnalSumber) return false
      return (
        j.no_bukti.toLowerCase().includes(q) ||
        j.keterangan.toLowerCase().includes(q) ||
        j.kode_event.toLowerCase().includes(q)
      )
    })
  }, [jurnal, jurnalSearch, jurnalSumber])

  const submitPendanaan = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/pelaporan/pendanaan", {
        method: "POST",
        body: JSON.stringify({ jenis: danaJenis, nominal: danaNominal, tanggal: danaTgl, keterangan: danaKet }),
      })
      toast("success", `Transaksi pendanaan ${res.no_bukti} diposting`)
      loadReports()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const previewAjp = async () => {
    try {
      const res = await apiFetch<any>("/api/pelaporan/ajp", {
        method: "POST",
        body: JSON.stringify({ preview: true }),
      })
      setAjpPreview(res)
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const handleClosing = async () => {
    try {
      const res = await apiFetch<any>("/api/pelaporan/closing", { method: "POST" })
      toast("success", `Penutupan buku berhasil! Status periode sekarang CLOSED. Laba Bersih: ${formatRp(res.laba_bersih)}`)
      setConfirmClose(false)
      await refreshMe()
      await loadReports()
    } catch (err: any) {
      toast("error", err.message)
      setConfirmClose(false)
    }
  }

  const role = user?.role_code || ""
  const lr = lap?.laba_rugi || {}
  const ek = lap?.perubahan_ekuitas || {}
  const nr = lap?.posisi_keuangan || {}
  const calk = lap?.calk || {}

  return (
    <div className="space-y-5">
      <div className="flex flex-wrap items-center justify-between gap-3 no-print">
        <div>
          <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Pelaporan Keuangan SAK EMKM (UC-05)</h1>
          <p className="text-sm text-muted-foreground">
            Laba Rugi, Perubahan Ekuitas, Posisi Keuangan, CALK (1–12), Neraca Saldo, Buku Besar, Jurnal Umum &amp; Penutupan Buku
          </p>
        </div>
        <div className="flex flex-wrap gap-2">
          {[
            ["sak", "Laporan Keuangan"],
            ["calk", "CALK (Catatan 1–12)"],
            ["nsd", "Neraca Saldo"],
            ["bb", "Buku Besar"],
            ["jurnal", "Jurnal Umum"],
            ["closing", "Pendanaan, AJP & Closing"],
          ].map(([k, lbl]) => (
            <Button key={k} size="sm" variant={tab === k ? "default" : "outline"} onClick={() => setTab(k as any)}>
              {lbl}
            </Button>
          ))}
          <Button size="sm" variant="secondary" onClick={() => window.print()}>
            <Printer className="h-4 w-4" /> Cetak / PDF
          </Button>
        </div>
      </div>

      {/* Print Header */}
      <div className="hidden print:block border-b pb-3 mb-4">
        <h2 className="text-xl font-bold">PT RUPA TAPAK</h2>
        <p className="text-xs">Laporan Keuangan SAK EMKM • Periode {periode?.bulan_tahun} • Mata Uang Rupiah</p>
      </div>

      {tab === "sak" && lap && (
        <div className="space-y-5">
          <div className="grid gap-5 lg:grid-cols-2">
            {/* Laba Rugi */}
            <Card>
              <CardHeader><CardTitle>Laporan Laba Rugi (Periode Berakhir 30 Nov 2026)</CardTitle></CardHeader>
              <CardContent className="overflow-x-auto">
                <table className="w-full text-xs">
                  <tbody>
                    <tr className="font-semibold bg-muted/40"><td colSpan={2} className="py-1.5 px-2">PENDAPATAN</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Penjualan Sepatu, Sandal &amp; Peralatan Sekolah</td><td className="py-1.5 px-2 text-right">{formatRp(lr.penjualan)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Pendapatan Jasa Reparasi &amp; Bordir</td><td className="py-1.5 px-2 text-right">{formatRp(lr.pendapatan_jasa)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Dikurangi: Retur &amp; Diskon Penjualan</td><td className="py-1.5 px-2 text-right text-rose-600">{formatRp(-(lr.retur_penjualan + lr.diskon_penjualan))}</td></tr>
                    <tr className="border-b font-bold"><td className="py-2 px-2">Total Pendapatan Bersih</td><td className="py-2 px-2 text-right">{formatRp(lr.pendapatan_bersih)}</td></tr>

                    <tr className="font-semibold bg-muted/40"><td colSpan={2} className="py-1.5 px-2">BEBAN POKOK &amp; OPERASIONAL</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Harga Pokok Penjualan (HPP) &amp; Selisih Persediaan</td><td className="py-1.5 px-2 text-right">{formatRp(lr.hpp_dan_selisih)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Beban Gaji dan Upah (Perajin &amp; Staf)</td><td className="py-1.5 px-2 text-right">{formatRp(lr.beban_gaji)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Beban Notaris, Perijinan &amp; Asuransi</td><td className="py-1.5 px-2 text-right">{formatRp(lr.beban_notaris_izin_asuransi)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Beban Pengiriman, Perlengkapan &amp; Kerugian Piutang</td><td className="py-1.5 px-2 text-right">{formatRp(lr.beban_kirim_perlengkapan_piutang)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Beban Depresiasi, Deplesi &amp; Amortisasi</td><td className="py-1.5 px-2 text-right">{formatRp(lr.beban_depresiasi_deplesi_amortisasi)}</td></tr>
                    <tr className="border-b font-bold"><td className="py-2 px-2">Total Beban Usaha</td><td className="py-2 px-2 text-right">{formatRp(lr.total_beban_usaha)}</td></tr>

                    <tr className="font-semibold bg-muted/40"><td colSpan={2} className="py-1.5 px-2">PENDAPATAN &amp; BEBAN LAIN-LAIN</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Pendapatan Denda Keterlambatan Pembeli</td><td className="py-1.5 px-2 text-right">{formatRp(lr.pendapatan_lain)}</td></tr>
                    <tr className="border-b"><td className="py-1.5 px-2">Beban Bunga, Denda &amp; Rugi Penghentian Aset</td><td className="py-1.5 px-2 text-right text-rose-600">{formatRp(-lr.beban_lain)}</td></tr>
                    <tr className="bg-emerald-500/10 font-bold text-sm">
                      <td className="py-2.5 px-2">LABA BERSIH PERIODE BERJALAN</td>
                      <td className="py-2.5 px-2 text-right text-emerald-700 dark:text-emerald-300">{formatRp(lr.laba_bersih)}</td>
                    </tr>
                  </tbody>
                </table>
              </CardContent>
            </Card>

            {/* Perubahan Ekuitas */}
            <Card>
              <CardHeader><CardTitle>Laporan Perubahan Ekuitas (30 Nov 2026)</CardTitle></CardHeader>
              <CardContent className="overflow-x-auto">
                <table className="w-full text-xs">
                  <thead>
                    <tr className="border-b text-muted-foreground">
                      <th className="py-2 text-left">Keterangan</th>
                      <th className="py-2 text-right">Modal Saham</th>
                      <th className="py-2 text-right">Saldo Laba</th>
                      <th className="py-2 text-right">Total Ekuitas</th>
                    </tr>
                  </thead>
                  <tbody>
                    <tr className="border-b"><td className="py-2">Saldo Awal (01 Sep 2026)</td><td className="py-2 text-right">Rp 0</td><td className="py-2 text-right">Rp 0</td><td className="py-2 text-right">Rp 0</td></tr>
                    <tr className="border-b"><td className="py-2">Setoran Modal &amp; Penerbitan Saham</td><td className="py-2 text-right">{formatRp(ek.setoran_modal_saham)}</td><td className="py-2 text-right">-</td><td className="py-2 text-right">{formatRp(ek.setoran_modal_saham)}</td></tr>
                    <tr className="border-b"><td className="py-2">Laba Bersih Periode Berjalan</td><td className="py-2 text-right">-</td><td className="py-2 text-right">{formatRp(ek.laba_bersih)}</td><td className="py-2 text-right">{formatRp(ek.laba_bersih)}</td></tr>
                    <tr className="border-b"><td className="py-2">Pembagian Dividen Tunai</td><td className="py-2 text-right">-</td><td className="py-2 text-right text-rose-600">{formatRp(-ek.dividen)}</td><td className="py-2 text-right text-rose-600">{formatRp(-ek.dividen)}</td></tr>
                    <tr className="bg-primary/5 font-bold text-sm">
                      <td className="py-2.5">Saldo Akhir (30 Nov 2026)</td>
                      <td className="py-2.5 text-right">{formatRp(ek.setoran_modal_saham)}</td>
                      <td className="py-2.5 text-right">{formatRp(ek.saldo_laba_akhir)}</td>
                      <td className="py-2.5 text-right">{formatRp(ek.total_ekuitas)}</td>
                    </tr>
                  </tbody>
                </table>
              </CardContent>
            </Card>
          </div>

          {/* Posisi Keuangan (Neraca) */}
          <Card>
            <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-2">
              <CardTitle>Laporan Posisi Keuangan (Neraca) per 30 November 2026</CardTitle>
              {nr.seimbang ? (
                <Badge variant="success" className="gap-1"><CheckCircle2 className="h-3.5 w-3.5" /> Aset = Liabilitas + Ekuitas ✔</Badge>
              ) : (
                <Badge variant="danger" className="gap-1"><AlertTriangle className="h-3.5 w-3.5" /> Tidak Seimbang</Badge>
              )}
            </CardHeader>
            <CardContent className="grid gap-6 md:grid-cols-2 overflow-x-auto">
              <table className="w-full text-xs">
                <thead><tr className="border-b bg-muted/40"><th className="py-2 px-2 text-left" colSpan={2}>ASET</th></tr></thead>
                <tbody>
                  <tr className="font-semibold"><td colSpan={2} className="py-1.5 px-2 text-muted-foreground">Aset Lancar</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Kas dan Bank serta Kas Kecil</td><td className="py-1.5 px-2 text-right">{formatRp(nr.kas_dan_kas_kecil)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Piutang Dagang (Neto)</td><td className="py-1.5 px-2 text-right">{formatRp(nr.piutang_neto)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Persediaan Barang Dagang</td><td className="py-1.5 px-2 text-right">{formatRp(nr.persediaan)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Perlengkapan &amp; Asuransi Di Muka</td><td className="py-1.5 px-2 text-right">{formatRp(nr.perlengkapan_dan_asuransi)}</td></tr>
                  <tr className="font-semibold"><td colSpan={2} className="py-1.5 px-2 text-muted-foreground">Aset Tidak Lancar</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Tanah</td><td className="py-1.5 px-2 text-right">{formatRp(nr.tanah)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Gedung, Peralatan &amp; Kendaraan (Neto)</td><td className="py-1.5 px-2 text-right">{formatRp(nr.gedung_peralatan_kendaraan_neto)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Sumber Daya Alam (Neto)</td><td className="py-1.5 px-2 text-right">{formatRp(nr.sda_neto)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Hak Merek Dagang &amp; Lisensi (Neto)</td><td className="py-1.5 px-2 text-right">{formatRp(nr.merek_neto)}</td></tr>
                  <tr className="bg-primary/10 font-bold text-sm"><td className="py-2.5 px-2">TOTAL ASET</td><td className="py-2.5 px-2 text-right">{formatRp(nr.total_aset)}</td></tr>
                </tbody>
              </table>

              <table className="w-full text-xs">
                <thead><tr className="border-b bg-muted/40"><th className="py-2 px-2 text-left" colSpan={2}>LIABILITAS &amp; EKUITAS</th></tr></thead>
                <tbody>
                  <tr className="font-semibold"><td colSpan={2} className="py-1.5 px-2 text-muted-foreground">Liabilitas Jangka Pendek</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Utang Dagang</td><td className="py-1.5 px-2 text-right">{formatRp(nr.utang_dagang)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Utang Gaji &amp; Upah</td><td className="py-1.5 px-2 text-right">{formatRp(nr.utang_gaji)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Utang Bunga</td><td className="py-1.5 px-2 text-right">{formatRp(nr.utang_bunga)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Utang Jangka Pendek (Bagian Lancar Bank)</td><td className="py-1.5 px-2 text-right">{formatRp(nr.utang_jangka_pendek)}</td></tr>
                  <tr className="font-semibold"><td colSpan={2} className="py-1.5 px-2 text-muted-foreground">Liabilitas Jangka Panjang</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Utang Bank</td><td className="py-1.5 px-2 text-right">{formatRp(nr.utang_bank)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Utang Obligasi</td><td className="py-1.5 px-2 text-right">{formatRp(nr.utang_obligasi)}</td></tr>
                  <tr className="font-semibold"><td colSpan={2} className="py-1.5 px-2 text-muted-foreground">Ekuitas</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Modal Saham</td><td className="py-1.5 px-2 text-right">{formatRp(nr.modal_saham)}</td></tr>
                  <tr className="border-b"><td className="py-1.5 px-2">Saldo Laba</td><td className="py-1.5 px-2 text-right">{formatRp(nr.saldo_laba)}</td></tr>
                  <tr className="bg-primary/10 font-bold text-sm"><td className="py-2.5 px-2">TOTAL LIABILITAS &amp; EKUITAS</td><td className="py-2.5 px-2 text-right">{formatRp(nr.total_liabilitas_ekuitas)}</td></tr>
                </tbody>
              </table>
            </CardContent>
          </Card>
        </div>
      )}

      {tab === "calk" && lap && (
        <Card>
          <CardHeader><CardTitle>Catatan atas Laporan Keuangan (CALK) — SAK EMKM Bab 6 (Catatan 1–12)</CardTitle></CardHeader>
          <CardContent className="space-y-4 text-xs leading-relaxed">
            <div><h4 className="font-bold text-sm">1. Pernyataan Kepatuhan SAK EMKM dan Gambaran Umum</h4><p className="text-muted-foreground mt-1">{calk.cat_1_kepatuhan}</p></div>
            <div><h4 className="font-bold text-sm">2. Ikhtisar Kebijakan Akuntansi Penting</h4><p className="text-muted-foreground mt-1">{calk.cat_2_kebijakan}</p></div>
            <div>
              <h4 className="font-bold text-sm">3. Kas dan Bank serta Kas Kecil</h4>
              <p>Kas &amp; Bank: <strong>{formatRp(calk.cat_3_kas?.kas_dan_bank)}</strong> • Kas Kecil (Imprest): <strong>{formatRp(calk.cat_3_kas?.kas_kecil)}</strong> • Total: <strong>{formatRp(calk.cat_3_kas?.total)}</strong></p>
            </div>
            <div>
              <h4 className="font-bold text-sm">4. Piutang Dagang (Neto) — Aging Schedule</h4>
              <p>Piutang Bruto: <strong>{formatRp(calk.cat_4_piutang?.bruto)}</strong> (Belum JT 1%: {formatRp(calk.cat_4_piutang?.belum_jt)}; Menunggak 1–30 hr 2,6%: {formatRp(calk.cat_4_piutang?.menunggak_1_30)}) • Cadangan Tercatat: <strong>{formatRp(calk.cat_4_piutang?.cadangan_tercatat)}</strong> • Piutang Neto: <strong>{formatRp(calk.cat_4_piutang?.neto)}</strong></p>
            </div>
            <div>
              <h4 className="font-bold text-sm">5. Persediaan Barang Dagang &amp; Biaya Dibayar di Muka</h4>
              <p>Selective (1.1.3.01): <strong>{formatRp(calk.cat_5_persediaan?.kulit_selective)}</strong> • FIFO (1.1.3.02): <strong>{formatRp(calk.cat_5_persediaan?.sekolah_fifo)}</strong> • Moving Average (1.1.3.03): <strong>{formatRp(calk.cat_5_persediaan?.tas_movavg)}</strong> • Total Persediaan: <strong>{formatRp(calk.cat_5_persediaan?.total_persediaan)}</strong> • Perlengkapan: {formatRp(calk.cat_5_persediaan?.perlengkapan)} • Asuransi DM: {formatRp(calk.cat_5_persediaan?.asuransi_dimuka)}</p>
            </div>
            <div>
              <h4 className="font-bold text-sm">6. Aset Tetap, Sumber Daya Alam, dan Hak Merek &amp; Lisensi</h4>
              <p>Tanah: {formatRp(calk.cat_6_aset?.tanah)} • Gedung: {formatRp(calk.cat_6_aset?.gedung_cost)} (Akum {formatRp(calk.cat_6_aset?.gedung_akum)}) • Peralatan &amp; Mesin: {formatRp(calk.cat_6_aset?.mesin_cost)} (Akum {formatRp(calk.cat_6_aset?.mesin_akum)}) • Kendaraan: {formatRp(calk.cat_6_aset?.kendaraan_cost)} (Akum {formatRp(calk.cat_6_aset?.kendaraan_akum)}) • SDA: {formatRp(calk.cat_6_aset?.sda_cost)} (Akum {formatRp(calk.cat_6_aset?.sda_akum)}) • Merek &amp; Lisensi: {formatRp(calk.cat_6_aset?.merek_cost)} (Akum {formatRp(calk.cat_6_aset?.merek_akum)})</p>
            </div>
            <div><h4 className="font-bold text-sm">7. Utang Dagang dan Utang Bunga</h4><p>Utang Dagang: <strong>{formatRp(calk.cat_7_utang_lancar?.utang_dagang)}</strong> • Utang Bunga: <strong>{formatRp(calk.cat_7_utang_lancar?.utang_bunga)}</strong> • Utang Gaji: <strong>{formatRp(calk.cat_7_utang_lancar?.utang_gaji)}</strong></p></div>
            <div><h4 className="font-bold text-sm">8. Utang Bank dan Utang Obligasi</h4><p>Bagian Lancar Utang Bank: <strong>{formatRp(calk.cat_8_utang_bank_obligasi?.utang_bank_lancar)}</strong> • Utang Bank Jangka Panjang: <strong>{formatRp(calk.cat_8_utang_bank_obligasi?.utang_bank_panjang)}</strong> • Utang Obligasi (kupon 9%): <strong>{formatRp(calk.cat_8_utang_bank_obligasi?.utang_obligasi)}</strong></p></div>
            <div><h4 className="font-bold text-sm">9. Modal Saham dan Saldo Laba</h4><p>Modal Saham: <strong>{formatRp(calk.cat_9_ekuitas?.modal_saham)}</strong> • Dividen: <strong>{formatRp(calk.cat_9_ekuitas?.dividen)}</strong> • Saldo Laba Akhir: <strong>{formatRp(calk.cat_9_ekuitas?.saldo_laba)}</strong></p></div>
            <div><h4 className="font-bold text-sm">10. Pendapatan Usaha</h4><p>Penjualan Barang: {formatRp(calk.cat_10_pendapatan?.penjualan)} • Pendapatan Jasa: {formatRp(calk.cat_10_pendapatan?.jasa)} • Retur: ({formatRp(calk.cat_10_pendapatan?.retur)}) • Diskon: ({formatRp(calk.cat_10_pendapatan?.diskon)}) • Bersih: <strong>{formatRp(calk.cat_10_pendapatan?.bersih)}</strong></p></div>
            <div><h4 className="font-bold text-sm">11. Beban Pokok dan Beban Usaha</h4><p>HPP: {formatRp(calk.cat_11_beban?.hpp)} • Selisih Persediaan: {formatRp(calk.cat_11_beban?.selisih_persediaan)} • Gaji &amp; Upah: {formatRp(calk.cat_11_beban?.gaji)} • Notaris &amp; Izin: {formatRp((calk.cat_11_beban?.notaris || 0) + (calk.cat_11_beban?.perijinan || 0))} • Asuransi &amp; Pengiriman: {formatRp((calk.cat_11_beban?.asuransi || 0) + (calk.cat_11_beban?.pengiriman || 0))} • Perlengkapan &amp; Kerugian Piutang: {formatRp((calk.cat_11_beban?.perlengkapan || 0) + (calk.cat_11_beban?.kerugian_piutang || 0))} • Depresiasi, Deplesi &amp; Amortisasi: {formatRp((calk.cat_11_beban?.depresiasi || 0) + (calk.cat_11_beban?.deplesi || 0) + (calk.cat_11_beban?.amortisasi || 0))}</p></div>
            <div><h4 className="font-bold text-sm">12. Pendapatan dan Beban Lain-Lain</h4><p>Pendapatan Denda Pembeli: {formatRp(calk.cat_12_lain?.pendapatan_denda)} • Beban Bunga: {formatRp(calk.cat_12_lain?.beban_bunga)} • Beban Denda Pemasok: {formatRp(calk.cat_12_lain?.beban_denda)} • Rugi Penghentian Aset: {formatRp(calk.cat_12_lain?.rugi_aset)}</p></div>
          </CardContent>
        </Card>
      )}

      {tab === "nsd" && nsd && (
        <Card>
          <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
            <CardTitle className="flex items-center gap-2">
              Neraca Saldo
              <Badge variant={nsd.seimbang ? "success" : "danger"}>{nsd.seimbang ? "Seimbang ✔" : "Tidak Seimbang"}</Badge>
            </CardTitle>
            <Select value={nsdMode} onChange={(e) => setNsdMode(e.target.value)} className="w-full sm:w-64 no-print">
              <option value="sebelum_ajp">Neraca Saldo Sebelum Penyesuaian</option>
              <option value="setelah_ajp">Neraca Saldo Setelah Penyesuaian (NSD)</option>
              <option value="setelah_penutup">Neraca Saldo Setelah Penutup</option>
            </Select>
          </CardHeader>
          <CardContent className="overflow-x-auto">
            <table className="w-full text-xs">
              <thead>
                <tr className="border-b text-muted-foreground">
                  <th className="py-2 text-left">Kode Akun</th>
                  <th className="py-2 text-left">Nama Akun</th>
                  <th className="py-2 text-left">Kategori</th>
                  <th className="py-2 text-right">Debit (Rp)</th>
                  <th className="py-2 text-right">Kredit (Rp)</th>
                </tr>
              </thead>
              <tbody>
                {(nsd.data || []).map((r: any) => (
                  <tr key={r.kode_akun} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{r.kode_akun}</td>
                    <td className="py-1.5">{r.nama_akun}</td>
                    <td className="py-1.5 text-muted-foreground">{r.kategori}</td>
                    <td className="py-1.5 text-right">{r.debit > 0 ? formatRp(r.debit) : "-"}</td>
                    <td className="py-1.5 text-right">{r.kredit > 0 ? formatRp(r.kredit) : "-"}</td>
                  </tr>
                ))}
              </tbody>
              <tfoot>
                <tr className="border-t font-bold bg-primary/10 text-sm">
                  <td colSpan={3} className="py-2.5 text-right pr-4">TOTAL NERACA SALDO</td>
                  <td className="py-2.5 text-right">{formatRp(nsd.total_debit)}</td>
                  <td className="py-2.5 text-right">{formatRp(nsd.total_kredit)}</td>
                </tr>
              </tfoot>
            </table>
          </CardContent>
        </Card>
      )}

      {tab === "bb" && (
        <Card>
          <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
            <CardTitle>Buku Besar per Akun</CardTitle>
            <Select value={bbAkun} onChange={(e) => setBbAkun(e.target.value)} className="w-full sm:w-80 no-print">
              {akunList.map((a) => (
                <option key={a.kode_akun} value={a.kode_akun}>{a.kode_akun} — {a.nama_akun}</option>
              ))}
            </Select>
          </CardHeader>
          <CardContent className="overflow-x-auto">
            <table className="w-full text-xs">
              <thead>
                <tr className="border-b text-muted-foreground">
                  <th className="py-2 text-left">Tanggal</th>
                  <th className="py-2 text-left">No. Bukti</th>
                  <th className="py-2 text-left">Keterangan</th>
                  <th className="py-2 text-right">Debit</th>
                  <th className="py-2 text-right">Kredit</th>
                  <th className="py-2 text-right">Saldo Berjalan</th>
                </tr>
              </thead>
              <tbody>
                {bb.map((r, i) => (
                  <tr key={i} className="border-b">
                    <td className="py-1.5 whitespace-nowrap">{formatTgl(r.tanggal)}</td>
                    <td className="py-1.5 font-mono">{r.no_bukti}</td>
                    <td className="py-1.5">{r.keterangan} <span className="text-muted-foreground">({r.uraian})</span></td>
                    <td className="py-1.5 text-right">{r.debit > 0 ? formatRp(r.debit) : "-"}</td>
                    <td className="py-1.5 text-right">{r.kredit > 0 ? formatRp(r.kredit) : "-"}</td>
                    <td className="py-1.5 text-right font-bold">{formatRp(r.saldo_berjalan)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </CardContent>
        </Card>
      )}

      {tab === "jurnal" && jurnal && (
        <Card>
          <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
            <div>
              <CardTitle>Jurnal Umum ({filteredJurnal.length} entri)</CardTitle>
              <p className="text-xs text-muted-foreground mt-1">
                Total Mutasi Debit: {formatRp(jurnal.total_debit)} • Total Mutasi Kredit: {formatRp(jurnal.total_kredit)}
              </p>
            </div>
            <div className="flex flex-col sm:flex-row gap-2 no-print">
              <SearchInput value={jurnalSearch} onChange={setJurnalSearch} placeholder="Cari bukti / keterangan..." className="w-full sm:w-52" />
              <Select value={jurnalSumber} onChange={(e) => setJurnalSumber(e.target.value)} className="w-full sm:w-40">
                <option value="ALL">Semua Sumber</option>
                <option value="PEMBELIAN">PEMBELIAN</option>
                <option value="PENJUALAN">PENJUALAN</option>
                <option value="PENGGAJIAN">PENGGAJIAN</option>
                <option value="EKUITAS">EKUITAS</option>
                <option value="AJP">AJP</option>
                <option value="CLOSING">CLOSING</option>
              </Select>
            </div>
          </CardHeader>
          <CardContent className="space-y-3">
            {filteredJurnal.map((j: any) => (
              <div key={j.jurnal_id} className="rounded-lg border p-3 text-xs space-y-2">
                <div className="flex flex-wrap items-center justify-between gap-2">
                  <div className="flex items-center gap-2">
                    <Badge variant="outline">{formatTgl(j.tanggal)}</Badge>
                    <span className="font-mono font-bold">{j.no_bukti}</span>
                    <Badge>{j.sumber}</Badge>
                    <span className="text-muted-foreground">{j.keterangan}</span>
                  </div>
                  <span className="font-semibold text-emerald-600">{formatRp(j.total_debit)}</span>
                </div>
                <table className="w-full text-[11px]">
                  <tbody>
                    {(j.lines || []).map((l: any, idx: number) => (
                      <tr key={idx} className="border-t">
                        <td className="py-1 font-mono w-20">{l.kode_akun}</td>
                        <td className={`py-1 ${l.kredit > 0 ? "pl-6 text-muted-foreground" : "font-medium"}`}>{l.nama_akun}</td>
                        <td className="py-1 text-right w-32">{l.debit > 0 ? formatRp(l.debit) : ""}</td>
                        <td className="py-1 text-right w-32">{l.kredit > 0 ? formatRp(l.kredit) : ""}</td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            ))}
          </CardContent>
        </Card>
      )}

      {tab === "closing" && (
        <div className="grid gap-5 lg:grid-cols-2">
          <Card>
            <CardHeader><CardTitle>Transaksi Pendanaan &amp; Ekuitas (ROLE_ACC)</CardTitle></CardHeader>
            <CardContent>
              <form onSubmit={submitPendanaan} className="space-y-3">
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Jenis Pendanaan</label>
                    <Select value={danaJenis} onChange={(e) => setDanaJenis(e.target.value)}>
                      <option value="SAHAM_TAMBAHAN">Penerbitan Saham Tambahan</option>
                      <option value="DIVIDEN">Pembagian Dividen Tunai</option>
                      <option value="OBLIGASI_TERBIT">Penerbitan Utang Obligasi</option>
                      <option value="OBLIGASI_LUNAS">Pelunasan Pokok Obligasi</option>
                    </Select>
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Tanggal</label>
                    <Input type="date" value={danaTgl} onChange={(e) => setDanaTgl(e.target.value)} />
                  </div>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Nominal (Rp)</label>
                  <Input type="number" min={1000} value={danaNominal} onChange={(e) => setDanaNominal(Number(e.target.value))} />
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Keterangan</label>
                  <Input value={danaKet} onChange={(e) => setDanaKet(e.target.value)} />
                </div>
                <JournalPreview
                  lines={
                    danaJenis === "DIVIDEN"
                      ? [{ kode_akun: "3.1.3.01", nama_akun: "Dividen", debit: danaNominal, kredit: 0 }, { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: 0, kredit: danaNominal }]
                      : danaJenis === "OBLIGASI_LUNAS"
                      ? [{ kode_akun: "2.2.2.01", nama_akun: "Utang Obligasi", debit: danaNominal, kredit: 0 }, { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: 0, kredit: danaNominal }]
                      : danaJenis === "OBLIGASI_TERBIT"
                      ? [{ kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: danaNominal, kredit: 0 }, { kode_akun: "2.2.2.01", nama_akun: "Utang Obligasi", debit: 0, kredit: danaNominal }]
                      : [{ kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: danaNominal, kredit: 0 }, { kode_akun: "3.1.1.01", nama_akun: "Modal Saham", debit: 0, kredit: danaNominal }]
                  }
                />
                <Button type="submit" className="w-full" disabled={role !== "ROLE_ACC"}>
                  Posting Transaksi Pendanaan
                </Button>
              </form>
            </CardContent>
          </Card>

          <Card>
            <CardHeader><CardTitle>Kalkulator AJP &amp; Penutupan Buku (Closing)</CardTitle></CardHeader>
            <CardContent className="space-y-4 text-xs">
              <div className="flex flex-wrap gap-2">
                <Button variant="outline" onClick={previewAjp}>Pratinjau Perhitungan AJP</Button>
                <Button
                  variant="destructive"
                  disabled={role !== "ROLE_ACC" || periode?.status_periode === "CLOSED"}
                  onClick={() => setConfirmClose(true)}
                >
                  <Lock className="h-4 w-4" />
                  {periode?.status_periode === "CLOSED" ? "Periode Sudah CLOSED" : "Tutup Periode & Posting Jurnal Penutup"}
                </Button>
              </div>
              {ajpPreview && (
                <div className="rounded-lg border p-3 space-y-1.5 bg-muted/40">
                  <div className="font-bold">Hasil Kalkulasi Engine AJP (berdasarkan Pengaturan Parameter):</div>
                  <div>Depresiasi Gedung (GL): <strong>{formatRp(ajpPreview.depresiasi_gedung)}</strong></div>
                  <div>Depresiasi Mesin (Jam Pakai): <strong>{formatRp(ajpPreview.depresiasi_mesin)}</strong></div>
                  <div>Depresiasi Kendaraan (DDB): <strong>{formatRp(ajpPreview.depresiasi_kendaraan)}</strong></div>
                  <div>Deplesi SDA: <strong>{formatRp(ajpPreview.deplesi_sda)}</strong> • Amortisasi Merek: <strong>{formatRp(ajpPreview.amortisasi_merek)}</strong></div>
                  <div>Beban Asuransi: <strong>{formatRp(ajpPreview.beban_asuransi)}</strong> • Cadangan Piutang Aging: <strong>{formatRp(ajpPreview.cadangan_piutang_target)}</strong></div>
                  <div>Beban Bunga Akrual: <strong>{formatRp(ajpPreview.beban_bunga)}</strong> • Reklasifikasi Utang Bank: <strong>{formatRp(ajpPreview.reklasifikasi_bank)}</strong></div>
                </div>
              )}
              <div className="rounded-lg border p-3 text-muted-foreground">
                Penutupan buku akan memverifikasi keseimbangan Neraca Saldo Setelah Penyesuaian (SUM(DR) == SUM(CR)), memposting jurnal penutup untuk menolkan akun 4.x, 5.x, 6.x, dan Dividen ke Saldo Laba (3.1.2.01), serta mengunci periode menjadi <strong>CLOSED</strong> sehingga transaksi baru ditolak (HTTP 403).
              </div>
            </CardContent>
          </Card>
        </div>
      )}

      <ConfirmDialog
        open={confirmClose}
        title="Konfirmasi Penutupan Buku Akhir Periode"
        description="Setelah periode ditutup (CLOSED), seluruh transaksi baru akan ditolak (HTTP 403) dan Jurnal Penutup akan diposting ke Buku Besar. Lanjutkan?"
        confirmLabel="Ya, Tutup Periode Sekarang"
        danger
        onConfirm={handleClosing}
        onCancel={() => setConfirmClose(false)}
      />
    </div>
  )
}

