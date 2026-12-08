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
  StatusBadge,
} from "@/components/ui"
import { JournalPreview, PreviewLine } from "@/components/JournalPreview"
import { PrintModal } from "@/components/PrintModal"
import { Printer, Plus, CheckCircle, RotateCcw, CreditCard, Wallet, AlertTriangle } from "lucide-react"

export function PembelianPage() {
  const { user, toast } = useAuth()
  const [tab, setTab] = useState<"daftar" | "po" | "tunai" | "aset" | "kas_kecil" | "kartu_utang" | "spp">("daftar")
  const [rows, setRows] = useState<any[]>([])
  const [vendors, setVendors] = useState<any[]>([])
  const [items, setItems] = useState<any[]>([])
  const [kasKecil, setKasKecil] = useState<any>(null)
  const [kartuUtang, setKartuUtang] = useState<any>(null)
  const [sppList, setSppList] = useState<any[]>([])
  const [search, setSearch] = useState("")
  const [statusFilter, setStatusFilter] = useState("ALL")
  const [sortAsc, setSortAsc] = useState(false)

  // Form PO / Tunai
  const [vendorId, setVendorId] = useState<number>(1)
  const [skuId, setSkuId] = useState<number>(1)
  const [qty, setQty] = useState<number>(10)
  const [hargaSatuan, setHargaSatuan] = useState<number>(250000)
  const [tanggal, setTanggal] = useState("2026-11-26")
  const [batchSeri, setBatchSeri] = useState("BATCH-NEW-01")
  const [keterangan, setKeterangan] = useState("Pengadaan barang dagangan")

  // Form Aset / Overhaul
  const [namaAset, setNamaAset] = useState("Overhaul Mesin Jahit Sol")
  const [kodeAkunAset, setKodeAkunAset] = useState("1.2.1.04")
  const [nominalAset, setNominalAset] = useState(5000000)
  const [kreditBankAset, setKreditBankAset] = useState(0)

  // Form Kas Kecil
  const [kkJenis, setKkJenis] = useState<"PENGELUARAN" | "PENGISIAN_KEMBALI">("PENGELUARAN")
  const [kkAkun, setKkAkun] = useState("6.1.5.01")
  const [kkNominal, setKkNominal] = useState(350000)
  const [kkKet, setKkKet] = useState("Pembelian ATK & benang toko")

  // Modal Bayar / Retur / Print
  const [selectedTrx, setSelectedTrx] = useState<any>(null)
  const [modalMode, setModalMode] = useState<"bayar" | "retur" | null>(null)
  const [bayarNominal, setBayarNominal] = useState(0)
  const [bayarDenda, setBayarDenda] = useState(0)
  const [bayarTgl, setBayarTgl] = useState("2026-11-28")
  const [returNilai, setReturNilai] = useState(0)
  const [returAlasan, setReturAlasan] = useState("Barang cacat / rusak saat inspeksi")
  const [confirmLpb, setConfirmLpb] = useState<any>(null)
  const [printDoc, setPrintDoc] = useState<{ title: string; docNo: string; data: any } | null>(null)

  const loadAll = async () => {
    try {
      const [p, v, it, kk, ku, sp] = await Promise.all([
        apiFetch("/api/pembelian"),
        apiFetch("/api/master/vendors"),
        apiFetch("/api/master/items"),
        apiFetch("/api/pembelian/kas-kecil"),
        apiFetch("/api/pembelian/kartu-utang"),
        apiFetch("/api/pembelian/spp"),
      ])
      setRows(p.data || [])
      setVendors(v.data || [])
      setItems(it.data || [])
      setKasKecil(kk)
      setKartuUtang(ku)
      setSppList(sp.data || [])
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  useEffect(() => {
    loadAll()
  }, [])

  const selectedVendor = vendors.find((v) => v.vendor_id === vendorId)
  const selectedItem = items.find((i) => i.sku_id === skuId)

  const filteredRows = useMemo(() => {
    const q = search.toLowerCase()
    const list = rows.filter((r) => {
      if (statusFilter !== "ALL" && r.status_dok !== statusFilter) return false
      return (
        r.no_po.toLowerCase().includes(q) ||
        r.nama_vendor.toLowerCase().includes(q) ||
        (r.keterangan || "").toLowerCase().includes(q)
      )
    })
    return [...list].sort((a, b) =>
      sortAsc ? a.tanggal.localeCompare(b.tanggal) : b.tanggal.localeCompare(a.tanggal)
    )
  }, [rows, search, statusFilter, sortAsc])

  const poPreviewLines: PreviewLine[] = useMemo(() => {
    const total = qty * hargaSatuan
    if (!selectedItem || total <= 0) return []
    return [
      { kode_akun: selectedItem.kode_akun_persediaan, nama_akun: "Persediaan (" + selectedItem.metode_valuasi + ")", debit: total, kredit: 0 },
      { kode_akun: tab === "tunai" ? "1.1.1.01" : "2.1.1.01", nama_akun: tab === "tunai" ? "Kas dan Bank" : "Utang Dagang", debit: 0, kredit: total },
    ]
  }, [selectedItem, qty, hargaSatuan, tab])

  const bayarPreviewLines: PreviewLine[] = useMemo(() => {
    if (!selectedTrx || modalMode !== "bayar" || bayarNominal <= 0) return []
    const is210 = (selectedTrx.termin || "").includes("2/10")
    const diffMs = new Date(bayarTgl).getTime() - new Date(selectedTrx.tanggal).getTime()
    const diffDays = Math.round(diffMs / 86400000)
    const getDiskon = is210 && diffDays >= 0 && diffDays <= 10 && bayarNominal === selectedTrx.sisa_utang
    const diskon = getDiskon ? Math.round(0.02 * selectedTrx.sisa_utang) : 0
    const kas = bayarNominal - diskon + (bayarDenda || 0)
    const lines: PreviewLine[] = [{ kode_akun: "2.1.1.01", nama_akun: "Utang Dagang", debit: bayarNominal, kredit: 0 }]
    if (bayarDenda > 0) lines.push({ kode_akun: "6.2.2.01", nama_akun: "Beban Denda Keterlambatan", debit: bayarDenda, kredit: 0 })
    if (diskon > 0) lines.push({ kode_akun: "1.1.3.01", nama_akun: "Persediaan (Diskon 2%)", debit: 0, kredit: diskon })
    lines.push({ kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: 0, kredit: kas })
    return lines
  }, [selectedTrx, modalMode, bayarNominal, bayarDenda, bayarTgl])

  const submitPo = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const endpoint = tab === "tunai" ? "/api/pembelian/tunai" : "/api/pembelian/po"
      const res = await apiFetch<any>(endpoint, {
        method: "POST",
        body: JSON.stringify({
          vendor_id: vendorId,
          tanggal,
          keterangan,
          items: [{ sku_id: skuId, qty, harga_satuan: hargaSatuan, batch_seri: batchSeri }],
        }),
      })
      toast("success", res.warning ? `${res.no_po} tersimpan. ${res.warning}` : `Berhasil menyimpan ${res.no_po}`)
      setTab("daftar")
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const handleApproveLpb = async () => {
    if (!confirmLpb) return
    try {
      const res = await apiFetch<any>(`/api/pembelian/${confirmLpb.trx_id}/lpb`, {
        method: "POST",
        body: JSON.stringify({ tanggal: confirmLpb.tanggal }),
      })
      toast("success", `LPB ${res.no_lpb} terverifikasi & jurnal ${res.no_jurnal} diposting`)
      setConfirmLpb(null)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
      setConfirmLpb(null)
    }
  }

  const submitBayarOrRetur = async (e: React.FormEvent) => {
    e.preventDefault()
    if (!selectedTrx) return
    try {
      if (modalMode === "bayar") {
        const res = await apiFetch<any>(`/api/pembelian/${selectedTrx.trx_id}/bayar`, {
          method: "POST",
          body: JSON.stringify({ tanggal: bayarTgl, nominal_bayar: bayarNominal, denda_kontrak: bayarDenda }),
        })
        toast("success", `BKK ${res.no_bukti} berhasil! Kas dibayar: ${formatRp(res.kas_dibayar)}`)
      } else if (modalMode === "retur") {
        const res = await apiFetch<any>(`/api/pembelian/${selectedTrx.trx_id}/retur`, {
          method: "POST",
          body: JSON.stringify({ tanggal: bayarTgl, nilai_retur: returNilai, alasan: returAlasan, sku_id: skuId, qty: 1 }),
        })
        toast("success", `Memo Debit ${res.no_bukti} berhasil dicatat.`)
      }
      setModalMode(null)
      setSelectedTrx(null)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const submitAset = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/pembelian/aset", {
        method: "POST",
        body: JSON.stringify({
          nama_aset: namaAset,
          kode_akun_aset: kodeAkunAset,
          nominal: nominalAset,
          kredit_bank: kreditBankAset,
          tanggal,
        }),
      })
      toast("success", `Aset ${res.kode_aset} dicatat (${res.no_bukti})`)
      setTab("daftar")
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const submitKasKecil = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/pembelian/kas-kecil", {
        method: "POST",
        body: JSON.stringify({
          jenis: kkJenis,
          kode_akun_beban: kkAkun,
          nominal: kkNominal,
          tanggal,
          keterangan: kkKet,
        }),
      })
      toast("success", res.message || `Kas Kecil ${res.no_bukti} diproses`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const role = user?.role_code || ""

  return (
    <div className="space-y-5">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Subsistem Pembelian (UC-01)</h1>
          <p className="text-sm text-muted-foreground">
            PO, Verifikasi 3-Way Match LPB, Retur (MD), Pelunasan (BKK), Aset Tetap &amp; Kas Kecil Imprest
          </p>
        </div>
        <div className="flex flex-wrap gap-2">
          {[
            ["daftar", "Daftar Pembelian"],
            ["po", "+ Buat PO Kredit"],
            ["tunai", "+ Beli Tunai"],
            ["aset", "+ Aset / Overhaul"],
            ["kas_kecil", "Kas Kecil Imprest"],
            ["kartu_utang", "Kartu Utang Vendor"],
            ["spp", `Draft SPP (${sppList.length})`],
          ].map(([k, lbl]) => (
            <Button
              key={k}
              size="sm"
              variant={tab === k ? "default" : "outline"}
              onClick={() => setTab(k as any)}
            >
              {lbl}
            </Button>
          ))}
        </div>
      </div>

      {tab === "daftar" && (
        <Card>
          <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
            <CardTitle>Transaksi Pembelian, LPB &amp; Utang Dagang</CardTitle>
            <div className="flex flex-wrap gap-2">
              <SearchInput value={search} onChange={setSearch} placeholder="Cari PO / Vendor..." className="w-full sm:w-56" />
              <Select value={statusFilter} onChange={(e) => setStatusFilter(e.target.value)} className="w-full sm:w-40">
                <option value="ALL">Semua Status</option>
                <option value="TERBUKA">TERBUKA</option>
                <option value="DITERIMA">DITERIMA</option>
                <option value="DIBAYAR">DIBAYAR</option>
              </Select>
              <Button size="sm" variant="outline" onClick={() => setSortAsc((s) => !s)}>
                Urut Tgl {sortAsc ? "↑" : "↓"}
              </Button>
            </div>
          </CardHeader>
          <CardContent className="overflow-x-auto">
            <table className="w-full text-xs">
              <thead>
                <tr className="border-b text-muted-foreground">
                  <th className="py-2 text-left">Tanggal</th>
                  <th className="py-2 text-left">No. PO / LPB</th>
                  <th className="py-2 text-left">Vendor</th>
                  <th className="py-2 text-left">Termin</th>
                  <th className="py-2 text-left">Status</th>
                  <th className="py-2 text-right">Total Neto</th>
                  <th className="py-2 text-right">Sisa Utang</th>
                  <th className="py-2 text-right">Aksi</th>
                </tr>
              </thead>
              <tbody>
                {filteredRows.map((r) => (
                  <tr key={r.trx_id} className="border-b hover:bg-muted/40">
                    <td className="py-2.5 whitespace-nowrap">{formatTgl(r.tanggal)}</td>
                    <td className="py-2.5">
                      <div className="font-semibold font-mono">{r.no_po}</div>
                      <div className="text-[11px] text-muted-foreground">{r.no_lpb || "-"}</div>
                    </td>
                    <td className="py-2.5">
                      <div className="font-medium">{r.kode_vendor} {r.nama_vendor}</div>
                      <div className="text-[11px] text-muted-foreground max-w-xs truncate">{r.keterangan}</div>
                    </td>
                    <td className="py-2.5">{r.termin}</td>
                    <td className="py-2.5"><StatusBadge status={r.status_dok} /></td>
                    <td className="py-2.5 text-right font-medium">{formatRp(r.total_neto)}</td>
                    <td className="py-2.5 text-right font-semibold">{formatRp(r.sisa_utang)}</td>
                    <td className="py-2.5 text-right space-x-1 whitespace-nowrap">
                      {r.status_dok === "TERBUKA" && role === "ROLE_WH" && (
                        <Button size="sm" onClick={() => setConfirmLpb(r)}>
                          <CheckCircle className="h-3.5 w-3.5" /> Terima LPB
                        </Button>
                      )}
                      {r.status_dok === "DITERIMA" && r.sisa_utang > 0 && (role === "ROLE_WH" || role === "ROLE_PURCH") && (
                        <Button
                          size="sm"
                          variant="outline"
                          onClick={() => {
                            setSelectedTrx(r)
                            setReturNilai(Math.min(1000000, r.sisa_utang))
                            setModalMode("retur")
                          }}
                        >
                          <RotateCcw className="h-3.5 w-3.5" /> Retur (MD)
                        </Button>
                      )}
                      {r.status_dok === "DITERIMA" && r.sisa_utang > 0 && role === "ROLE_CASHIER" && (
                        <Button
                          size="sm"
                          onClick={() => {
                            setSelectedTrx(r)
                            setBayarNominal(r.sisa_utang)
                            setBayarDenda(0)
                            setModalMode("bayar")
                          }}
                        >
                          <CreditCard className="h-3.5 w-3.5" /> Bayar (BKK)
                        </Button>
                      )}
                      <Button
                        size="sm"
                        variant="ghost"
                        onClick={() =>
                          setPrintDoc({
                            title: r.status_dok === "DIBAYAR" ? "Bukti Kas Keluar (BKK)" : "Laporan Penerimaan Barang (LPB)",
                            docNo: r.no_lpb || r.no_po,
                            data: r,
                          })
                        }
                      >
                        <Printer className="h-3.5 w-3.5" />
                      </Button>
                    </td>
                  </tr>
                ))}
              </tbody>
            </table>
          </CardContent>
        </Card>
      )}

      {(tab === "po" || tab === "tunai") && (
        <div className="grid gap-5 lg:grid-cols-2">
          <Card>
            <CardHeader>
              <CardTitle>{tab === "tunai" ? "Pembelian Tunai Seketika" : "Buat Purchase Order (PO Kredit)"}</CardTitle>
            </CardHeader>
            <CardContent>
              <form onSubmit={submitPo} className="space-y-3.5">
                {tab === "tunai" && selectedVendor?.termin?.includes("2/10") && (
                  <div className="rounded-lg border border-amber-300 bg-amber-50 dark:bg-amber-950/40 p-3 text-xs text-amber-800 dark:text-amber-200 flex gap-2">
                    <AlertTriangle className="h-4 w-4 shrink-0 mt-0.5" />
                    <span>
                      Peringatan Kebijakan (Bab 10.8): Vendor {selectedVendor.kode_vendor} bertermin {selectedVendor.termin}.
                      Pembelian tunai seketika tidak mendapat diskon 2/10 (kecuali diaktifkan di Pengaturan oleh Akuntansi).
                    </span>
                  </div>
                )}
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Vendor / Pemasok</label>
                    <Select value={vendorId} onChange={(e) => setVendorId(Number(e.target.value))}>
                      {vendors.map((v) => (
                        <option key={v.vendor_id} value={v.vendor_id}>
                          {v.kode_vendor} - {v.nama_vendor} ({v.termin})
                        </option>
                      ))}
                    </Select>
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Tanggal Transaksi</label>
                    <Input type="date" value={tanggal} onChange={(e) => setTanggal(e.target.value)} />
                  </div>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Item Persediaan (SKU)</label>
                  <Select
                    value={skuId}
                    onChange={(e) => {
                      const id = Number(e.target.value)
                      setSkuId(id)
                      const found = items.find((i) => i.sku_id === id)
                      if (found) setHargaSatuan(found.hpp_standar)
                    }}
                  >
                    {items.map((i) => (
                      <option key={i.sku_id} value={i.sku_id}>
                        {i.kode_sku} - {i.nama_item} ({i.metode_valuasi})
                      </option>
                    ))}
                  </Select>
                </div>
                <div className="grid grid-cols-1 sm:grid-cols-3 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Qty</label>
                    <Input type="number" min={1} value={qty} onChange={(e) => setQty(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Harga Beli Satuan (Rp)</label>
                    <Input type="number" min={100} value={hargaSatuan} onChange={(e) => setHargaSatuan(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Batch / Seri</label>
                    <Input value={batchSeri} onChange={(e) => setBatchSeri(e.target.value)} />
                  </div>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Keterangan</label>
                  <Input value={keterangan} onChange={(e) => setKeterangan(e.target.value)} />
                </div>
                <Button type="submit" className="w-full">
                  <Plus className="h-4 w-4" />
                  {tab === "tunai" ? "Simpan & Posting Pembelian Tunai" : "Buat Purchase Order (Status TERBUKA)"}
                </Button>
              </form>
            </CardContent>
          </Card>

          <JournalPreview
            title={tab === "po" ? "Pratinjau Jurnal Saat Verifikasi LPB" : "Pratinjau Jurnal Pembelian Tunai"}
            lines={poPreviewLines}
          />
        </div>
      )}

      {tab === "aset" && (
        <div className="grid gap-5 lg:grid-cols-2">
          <Card>
            <CardHeader>
              <CardTitle>Pengadaan Aset Tetap &amp; Kapitalisasi Overhaul</CardTitle>
            </CardHeader>
            <CardContent>
              <form onSubmit={submitAset} className="space-y-3.5">
                <div className="space-y-1">
                  <label className="text-xs font-medium">Akun Aset Tujuan</label>
                  <Select value={kodeAkunAset} onChange={(e) => setKodeAkunAset(e.target.value)}>
                    <option value="1.2.1.01">1.2.1.01 Tanah</option>
                    <option value="1.2.1.02">1.2.1.02 Gedung dan Bangunan</option>
                    <option value="1.2.1.04">1.2.1.04 Peralatan dan Mesin Jahit/Bordir (atau Overhaul)</option>
                    <option value="1.2.1.06">1.2.1.06 Kendaraan</option>
                    <option value="1.1.4.01">1.1.4.01 Perlengkapan Toko &amp; Reparasi</option>
                  </Select>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Nama Aset / Deskripsi Overhaul</label>
                  <Input value={namaAset} onChange={(e) => setNamaAset(e.target.value)} required />
                </div>
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Nilai Perolehan (Rp)</label>
                    <Input type="number" min={1000} value={nominalAset} onChange={(e) => setNominalAset(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Porsi Kredit Bank (Rp)</label>
                    <Input type="number" min={0} value={kreditBankAset} onChange={(e) => setKreditBankAset(Number(e.target.value))} />
                  </div>
                </div>
                <Button type="submit" className="w-full">Simpan &amp; Posting Jurnal Aset</Button>
              </form>
            </CardContent>
          </Card>
          <JournalPreview
            lines={[
              { kode_akun: kodeAkunAset, nama_akun: namaAset, debit: nominalAset, kredit: 0 },
              ...(nominalAset - kreditBankAset > 0
                ? [{ kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: 0, kredit: nominalAset - kreditBankAset }]
                : []),
              ...(kreditBankAset > 0
                ? [{ kode_akun: "2.2.1.01", nama_akun: "Utang Bank", debit: 0, kredit: kreditBankAset }]
                : []),
            ]}
          />
        </div>
      )}

      {tab === "kas_kecil" && kasKecil && (
        <div className="grid gap-5 lg:grid-cols-2">
          <Card>
            <CardHeader>
              <CardTitle className="flex items-center justify-between">
                <span className="flex items-center gap-2"><Wallet className="h-4 w-4" /> Kas Kecil Imprest (Rp 5.000.000)</span>
                <Badge variant={kasKecil.perlu_isi_ulang ? "danger" : "success"}>
                  Saldo: {formatRp(kasKecil.saldo_tersedia)}
                </Badge>
              </CardTitle>
            </CardHeader>
            <CardContent className="space-y-4">
              <form onSubmit={submitKasKecil} className="space-y-3">
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Jenis Transaksi</label>
                    <Select value={kkJenis} onChange={(e) => setKkJenis(e.target.value as any)}>
                      <option value="PENGELUARAN">Pengeluaran (Maks Rp 750.000)</option>
                      <option value="PENGISIAN_KEMBALI">Pengisian Kembali Imprest</option>
                    </Select>
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Tanggal</label>
                    <Input type="date" value={tanggal} onChange={(e) => setTanggal(e.target.value)} />
                  </div>
                </div>
                {kkJenis === "PENGELUARAN" && (
                  <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Akun Beban</label>
                      <Select value={kkAkun} onChange={(e) => setKkAkun(e.target.value)}>
                        <option value="6.1.5.01">6.1.5.01 Beban Perlengkapan</option>
                        <option value="6.1.4.01">6.1.4.01 Beban Pengiriman</option>
                      </Select>
                    </div>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Nominal (≤ Rp 750.000)</label>
                      <Input type="number" max={750000} min={1000} value={kkNominal} onChange={(e) => setKkNominal(Number(e.target.value))} />
                    </div>
                  </div>
                )}
                <div className="space-y-1">
                  <label className="text-xs font-medium">Keterangan</label>
                  <Input value={kkKet} onChange={(e) => setKkKet(e.target.value)} />
                </div>
                <Button type="submit" className="w-full">
                  {kkJenis === "PENGELUARAN" ? "Catat Voucher Kas Kecil" : `Isi Ulang (${formatRp(kasKecil.belum_diisi_ulang)}) & Posting Jurnal`}
                </Button>
              </form>
            </CardContent>
          </Card>

          <Card>
            <CardHeader><CardTitle>Riwayat Mutasi Kas Kecil</CardTitle></CardHeader>
            <CardContent className="overflow-x-auto">
              <table className="w-full text-xs">
                <thead>
                  <tr className="border-b text-muted-foreground">
                    <th className="py-1.5 text-left">Tanggal</th>
                    <th className="py-1.5 text-left">Bukti / Jenis</th>
                    <th className="py-1.5 text-right">Nominal</th>
                    <th className="py-1.5 text-right">Status</th>
                  </tr>
                </thead>
                <tbody>
                  {(kasKecil.data || []).map((k: any) => (
                    <tr key={k.kas_kecil_id} className="border-b">
                      <td className="py-2">{formatTgl(k.tanggal)}</td>
                      <td className="py-2">
                        <div className="font-mono font-semibold">{k.no_bukti}</div>
                        <div className="text-[11px] text-muted-foreground">{k.keterangan}</div>
                      </td>
                      <td className="py-2 text-right font-medium">{formatRp(k.nominal)}</td>
                      <td className="py-2 text-right"><Badge variant="outline">{k.status_isi_ulang}</Badge></td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </CardContent>
          </Card>
        </div>
      )}

      {tab === "kartu_utang" && kartuUtang && (
        <Card>
          <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-2">
            <CardTitle>Kartu Utang Dagang per Pemasok (Total: {formatRp(kartuUtang.total_utang_dagang)})</CardTitle>
            <Button size="sm" variant="outline" onClick={() => window.print()}>
              <Printer className="h-4 w-4" /> Cetak Kartu Utang
            </Button>
          </CardHeader>
          <CardContent className="overflow-x-auto">
            <table className="w-full text-xs">
              <thead>
                <tr className="border-b text-muted-foreground">
                  <th className="py-2 text-left">Kode</th>
                  <th className="py-2 text-left">Nama Vendor</th>
                  <th className="py-2 text-left">Termin</th>
                  <th className="py-2 text-right">Total Beli</th>
                  <th className="py-2 text-right">Retur</th>
                  <th className="py-2 text-right">Dibayar</th>
                  <th className="py-2 text-right">Saldo Utang</th>
                </tr>
              </thead>
              <tbody>
                {(kartuUtang.data || []).map((k: any) => (
                  <tr key={k.vendor_id} className="border-b">
                    <td className="py-2 font-mono">{k.kode_vendor}</td>
                    <td className="py-2 font-medium">{k.nama_vendor}</td>
                    <td className="py-2">{k.termin}</td>
                    <td className="py-2 text-right">{formatRp(k.total_beli)}</td>
                    <td className="py-2 text-right">{formatRp(k.total_retur)}</td>
                    <td className="py-2 text-right">{formatRp(k.total_bayar)}</td>
                    <td className="py-2 text-right font-bold">{formatRp(k.saldo_utang)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          </CardContent>
        </Card>
      )}

      {tab === "spp" && (
        <Card>
          <CardHeader><CardTitle>Draft Surat Permintaan Pembelian (Notifikasi ROP)</CardTitle></CardHeader>
          <CardContent className="overflow-x-auto">
            <table className="w-full text-xs">
              <thead>
                <tr className="border-b text-muted-foreground">
                  <th className="py-2 text-left">No. SPP</th>
                  <th className="py-2 text-left">SKU &amp; Nama Barang</th>
                  <th className="py-2 text-right">Stok Saat Ini</th>
                  <th className="py-2 text-right">Batas ROP</th>
                  <th className="py-2 text-right">Qty Rekomendasi</th>
                  <th className="py-2 text-right">Status</th>
                </tr>
              </thead>
              <tbody>
                {sppList.map((s) => (
                  <tr key={s.spp_id} className="border-b">
                    <td className="py-2 font-mono font-semibold">{s.no_spp}</td>
                    <td className="py-2">{s.kode_sku} — {s.nama_item}</td>
                    <td className="py-2 text-right text-rose-600 font-bold">{s.stok_saat_ini}</td>
                    <td className="py-2 text-right">{s.rop}</td>
                    <td className="py-2 text-right font-semibold">{s.qty_rekomendasi}</td>
                    <td className="py-2 text-right"><StatusBadge status={s.status_spp} /></td>
                  </tr>
                ))}
              </tbody>
            </table>
          </CardContent>
        </Card>
      )}

      <ConfirmDialog
        open={!!confirmLpb}
        title="Verifikasi 3-Way Match & Terima Barang (LPB)"
        description={`Konfirmasi barang sesuai & tanpa cacat untuk ${confirmLpb?.no_po} senilai ${formatRp(confirmLpb?.total_neto)}? Jurnal pembelian kredit akan otomatis diposting ke Buku Besar.`}
        confirmLabel="Ya, Terima & Posting Jurnal"
        onConfirm={handleApproveLpb}
        onCancel={() => setConfirmLpb(null)}
      />

      {modalMode && selectedTrx && (
        <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/50 p-3 sm:p-4 overflow-y-auto no-print">
          <Card className="w-full max-w-lg max-h-[92vh] overflow-y-auto shadow-xl">
            <CardHeader>
              <CardTitle>
                {modalMode === "bayar" ? `Pelunasan Utang (BKK) — ${selectedTrx.no_po}` : `Retur Pembelian (Memo Debit) — ${selectedTrx.no_po}`}
              </CardTitle>
            </CardHeader>
            <CardContent>
              <form onSubmit={submitBayarOrRetur} className="space-y-3.5">
                <div className="text-xs text-muted-foreground">
                  Vendor: <strong>{selectedTrx.nama_vendor}</strong> • Termin: <strong>{selectedTrx.termin}</strong> • Sisa Utang: <strong>{formatRp(selectedTrx.sisa_utang)}</strong>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Tanggal</label>
                  <Input type="date" value={bayarTgl} onChange={(e) => setBayarTgl(e.target.value)} />
                </div>
                {modalMode === "bayar" ? (
                  <>
                    <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                      <div className="space-y-1">
                        <label className="text-xs font-medium">Nominal Pokok Bayar (Rp)</label>
                        <Input type="number" max={selectedTrx.sisa_utang} min={1} value={bayarNominal} onChange={(e) => setBayarNominal(Number(e.target.value))} />
                      </div>
                      <div className="space-y-1">
                        <label className="text-xs font-medium">Denda Kontrak (jika terlambat)</label>
                        <Input type="number" min={0} value={bayarDenda} onChange={(e) => setBayarDenda(Number(e.target.value))} />
                      </div>
                    </div>
                    <JournalPreview lines={bayarPreviewLines} />
                  </>
                ) : (
                  <>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Nilai Retur (Rp)</label>
                      <Input type="number" max={selectedTrx.sisa_utang} min={1} value={returNilai} onChange={(e) => setReturNilai(Number(e.target.value))} />
                    </div>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Alasan Retur</label>
                      <Input value={returAlasan} onChange={(e) => setReturAlasan(e.target.value)} />
                    </div>
                    <JournalPreview
                      lines={[
                        { kode_akun: "2.1.1.01", nama_akun: "Utang Dagang", debit: returNilai, kredit: 0 },
                        { kode_akun: "1.1.3.01", nama_akun: "Persediaan", debit: 0, kredit: returNilai },
                      ]}
                    />
                  </>
                )}
                <div className="flex justify-end gap-2 pt-2">
                  <Button type="button" variant="outline" onClick={() => setModalMode(null)}>Batal</Button>
                  <Button type="submit">Simpan &amp; Posting Jurnal</Button>
                </div>
              </form>
            </CardContent>
          </Card>
        </div>
      )}

      <PrintModal
        open={!!printDoc}
        title={printDoc?.title || ""}
        docNo={printDoc?.docNo}
        onClose={() => setPrintDoc(null)}
      >
        {printDoc?.data && (
          <div className="space-y-3">
            <div className="grid grid-cols-1 sm:grid-cols-2 gap-2 text-xs">
              <div><strong>Vendor:</strong> {printDoc.data.kode_vendor} {printDoc.data.nama_vendor}</div>
              <div><strong>Tanggal:</strong> {formatTgl(printDoc.data.tanggal)}</div>
              <div><strong>No. PO:</strong> {printDoc.data.no_po}</div>
              <div><strong>Termin:</strong> {printDoc.data.termin}</div>
            </div>
            <table className="w-full border-collapse border text-xs">
              <thead>
                <tr className="bg-slate-100">
                  <th className="border p-2 text-left">Keterangan</th>
                  <th className="border p-2 text-right">Subtotal</th>
                  <th className="border p-2 text-right">Diskon / Retur</th>
                  <th className="border p-2 text-right">Total Neto</th>
                </tr>
              </thead>
              <tbody>
                <tr>
                  <td className="border p-2">{printDoc.data.keterangan}</td>
                  <td className="border p-2 text-right">{formatRp(printDoc.data.subtotal)}</td>
                  <td className="border p-2 text-right">{formatRp((printDoc.data.diskon_didapat || 0) + (printDoc.data.retur_total || 0))}</td>
                  <td className="border p-2 text-right font-bold">{formatRp(printDoc.data.total_neto)}</td>
                </tr>
              </tbody>
            </table>
          </div>
        )}
      </PrintModal>
    </div>
  )
}

