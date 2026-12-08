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
import { Printer, Truck, RotateCcw, Banknote, Calculator } from "lucide-react"

export function PenjualanPage() {
  const { user, toast } = useAuth()
  const [tab, setTab] = useState<"daftar" | "so" | "tunai" | "oportunitas">("daftar")
  const [rows, setRows] = useState<any[]>([])
  const [customers, setCustomers] = useState<any[]>([])
  const [items, setItems] = useState<any[]>([])
  const [search, setSearch] = useState("")
  const [statusFilter, setStatusFilter] = useState("ALL")

  // Form SO / Tunai
  const [custId, setCustId] = useState(1)
  const [skuId, setSkuId] = useState(6)
  const [qty, setQty] = useState(10)
  const [hargaJual, setHargaJual] = useState(140000)
  const [batchSeri, setBatchSeri] = useState("")
  const [tanggal, setTanggal] = useState("2026-11-26")
  const [ket, setKet] = useState("Penjualan barang dagangan")

  // Modal BKM / Retur / Hapus
  const [selectedTrx, setSelectedTrx] = useState<any>(null)
  const [modalMode, setModalMode] = useState<"bayar" | "retur" | null>(null)
  const [bayarTgl, setBayarTgl] = useState("2026-11-28")
  const [bayarNominal, setBayarNominal] = useState(0)
  const [returNilai, setReturNilai] = useState(0)
  const [returHpp, setReturHpp] = useState(0)
  const [returAlasan, setReturAlasan] = useState("Barang tidak sesuai pesanan")
  const [confirmKirim, setConfirmKirim] = useState<any>(null)
  const [printDoc, setPrintDoc] = useState<{ title: string; docNo: string; data: any } | null>(null)

  // Kalkulator Oportunitas Diskon
  const [opDiskon, setOpDiskon] = useState(2)
  const [opDiscDays, setOpDiscDays] = useState(10)
  const [opNetDays, setOpNetDays] = useState(30)
  const [opModal, setOpModal] = useState(12)
  const [opResult, setOpResult] = useState<any>(null)

  const loadAll = async () => {
    try {
      const [pj, c, it] = await Promise.all([
        apiFetch("/api/penjualan"),
        apiFetch("/api/master/customers"),
        apiFetch("/api/master/items"),
      ])
      setRows(pj.data || [])
      setCustomers(c.data || [])
      setItems(it.data || [])
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  useEffect(() => {
    loadAll()
  }, [])

  const calcOportunitas = async () => {
    try {
      const res = await apiFetch(
        `/api/penjualan/oportunitas-diskon?diskon_pct=${opDiskon}&discount_days=${opDiscDays}&net_days=${opNetDays}&biaya_modal=${opModal}`
      )
      setOpResult(res)
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  useEffect(() => {
    if (tab === "oportunitas") calcOportunitas()
  }, [tab])

  const selectedItem = items.find((i) => i.sku_id === skuId)
  const filteredRows = useMemo(() => {
    const q = search.toLowerCase()
    return rows.filter((r) => {
      if (statusFilter !== "ALL" && r.status_dok !== statusFilter) return false
      return (
        r.no_so.toLowerCase().includes(q) ||
        (r.no_faktur || "").toLowerCase().includes(q) ||
        r.nama_customer.toLowerCase().includes(q)
      )
    })
  }, [rows, search, statusFilter])

  const salePreviewLines: PreviewLine[] = useMemo(() => {
    const tot = qty * hargaJual
    if (!selectedItem || tot <= 0) return []
    const estHpp = qty * (selectedItem.hpp_standar || 0)
    const isCash = tab === "tunai"
    return [
      { kode_akun: isCash ? "1.1.1.01" : "1.1.2.01", nama_akun: isCash ? "Kas dan Bank" : "Piutang Dagang", debit: tot, kredit: 0 },
      { kode_akun: "4.1.1.01", nama_akun: "Penjualan", debit: 0, kredit: tot },
      { kode_akun: "5.1.1.01", nama_akun: "Harga Pokok Penjualan (estimasi)", debit: estHpp, kredit: 0 },
      { kode_akun: selectedItem.kode_akun_persediaan, nama_akun: "Persediaan (" + selectedItem.metode_valuasi + ")", debit: 0, kredit: estHpp },
    ]
  }, [selectedItem, qty, hargaJual, tab])

  const bkmPreviewLines: PreviewLine[] = useMemo(() => {
    if (!selectedTrx || modalMode !== "bayar" || bayarNominal <= 0) return []
    const selisih = Math.round((new Date(bayarTgl).getTime() - new Date(selectedTrx.tanggal).getTime()) / 86400000)
    const telat = Math.round((new Date(bayarTgl).getTime() - new Date(selectedTrx.jatuh_tempo || selectedTrx.tanggal).getTime()) / 86400000)
    const is210 = (selectedTrx.termin || "").includes("2/10")
    if (is210 && selisih >= 0 && selisih <= 10 && bayarNominal === selectedTrx.sisa_piutang) {
      const diskon = Math.round(0.02 * selectedTrx.sisa_piutang)
      const kas = selectedTrx.sisa_piutang - diskon
      return [
        { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: kas, kredit: 0 },
        { kode_akun: "4.1.3.02", nama_akun: "Diskon Penjualan (2%)", debit: diskon, kredit: 0 },
        { kode_akun: "1.1.2.01", nama_akun: "Piutang Dagang", debit: 0, kredit: selectedTrx.sisa_piutang },
      ]
    }
    if (telat > 0) {
      const denda = Math.round(0.015 * bayarNominal)
      return [
        { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: bayarNominal + denda, kredit: 0 },
        { kode_akun: "1.1.2.01", nama_akun: "Piutang Dagang", debit: 0, kredit: bayarNominal },
        { kode_akun: "4.2.1.01", nama_akun: "Pendapatan Denda Keterlambatan (1,5%)", debit: 0, kredit: denda },
      ]
    }
    return [
      { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: bayarNominal, kredit: 0 },
      { kode_akun: "1.1.2.01", nama_akun: "Piutang Dagang", debit: 0, kredit: bayarNominal },
    ]
  }, [selectedTrx, modalMode, bayarNominal, bayarTgl])

  const submitSale = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const endpoint = tab === "tunai" ? "/api/penjualan/tunai" : "/api/penjualan/so"
      const res = await apiFetch<any>(endpoint, {
        method: "POST",
        body: JSON.stringify({
          customer_id: tab === "tunai" ? 20 : custId,
          tanggal,
          keterangan: ket,
          items: [{ sku_id: skuId, qty, harga_jual: hargaJual, batch_seri: batchSeri }],
        }),
      })
      toast("success", tab === "tunai" ? `Penjualan Tunai ${res.no_faktur} berhasil (HPP ${formatRp(res.total_hpp)})` : `SO ${res.no_so} dibuat (Status DIPESAN)`)
      setTab("daftar")
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const handleKirimSo = async () => {
    if (!confirmKirim) return
    try {
      const res = await apiFetch<any>(`/api/penjualan/${confirmKirim.trx_id}/kirim`, {
        method: "POST",
        body: JSON.stringify({ tanggal: confirmKirim.tanggal }),
      })
      toast("success", `Surat Jalan ${res.no_sj} & Faktur ${res.no_faktur} terbit! HPP: ${formatRp(res.total_hpp)}`)
      setConfirmKirim(null)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
      setConfirmKirim(null)
    }
  }

  const submitModal = async (e: React.FormEvent) => {
    e.preventDefault()
    if (!selectedTrx) return
    try {
      if (modalMode === "bayar") {
        const res = await apiFetch<any>(`/api/penjualan/${selectedTrx.trx_id}/bayar`, {
          method: "POST",
          body: JSON.stringify({ tanggal: bayarTgl, nominal_bayar: bayarNominal }),
        })
        toast("success", `BKM ${res.no_bukti} tercatat! Kas diterima: ${formatRp(res.kas_diterima)}`)
      } else if (modalMode === "retur") {
        const res = await apiFetch<any>(`/api/penjualan/${selectedTrx.trx_id}/retur`, {
          method: "POST",
          body: JSON.stringify({
            tanggal: bayarTgl,
            nilai_retur: returNilai,
            nilai_hpp: returHpp,
            sku_id: skuId,
            qty: 1,
            alasan: returAlasan,
          }),
        })
        toast("success", `Memo Kredit ${res.no_bukti} tercatat`)
      }
      setModalMode(null)
      setSelectedTrx(null)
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
          <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Subsistem Penjualan</h1>
          <p className="text-sm text-muted-foreground">
            SO, Surat Jalan, Cash Sales, Retur (MK), BKM &amp; Kalkulator Diskon 2/10
          </p>
        </div>
        <div className="flex flex-wrap gap-2">
          {[
            ["daftar", "Daftar Penjualan"],
            ["so", "+ Sales Order (Kredit)"],
            ["tunai", "+ Penjualan Tunai (Kasir)"],
            ["oportunitas", "Kalkulator Diskon 2/10"],
          ].map(([k, lbl]) => (
            <Button key={k} size="sm" variant={tab === k ? "default" : "outline"} onClick={() => setTab(k as any)}>
              {lbl}
            </Button>
          ))}
        </div>
      </div>

      {tab === "daftar" && (
        <Card>
          <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
            <CardTitle>Daftar Faktur Penjualan &amp; Sales Order</CardTitle>
            <div className="flex flex-wrap gap-2">
              <SearchInput value={search} onChange={setSearch} placeholder="Cari SO/FJ/Pelanggan..." className="w-full sm:w-56" />
              <Select value={statusFilter} onChange={(e) => setStatusFilter(e.target.value)} className="w-full sm:w-40">
                <option value="ALL">Semua Status</option>
                <option value="DIPESAN">DIPESAN</option>
                <option value="TERKIRIM">TERKIRIM</option>
                <option value="PARSIAL">PARSIAL</option>
                <option value="LUNAS">LUNAS</option>
              </Select>
            </div>
          </CardHeader>
          <CardContent className="overflow-x-auto">
            <table className="w-full text-xs">
              <thead>
                <tr className="border-b text-muted-foreground">
                  <th className="py-2 text-left">Tanggal</th>
                  <th className="py-2 text-left">No. SO / FJ / SJ</th>
                  <th className="py-2 text-left">Pelanggan</th>
                  <th className="py-2 text-left">Termin</th>
                  <th className="py-2 text-left">Status</th>
                  <th className="py-2 text-right">Total Neto</th>
                  <th className="py-2 text-right">Aksi</th>
                </tr>
              </thead>
              <tbody>
                {filteredRows.map((r) => (
                  <tr key={r.trx_id} className="border-b hover:bg-muted/40">
                    <td className="py-2.5 whitespace-nowrap">{formatTgl(r.tanggal)}</td>
                    <td className="py-2.5">
                      <div className="font-mono font-semibold">{r.no_faktur || r.no_so}</div>
                      <div className="text-[11px] text-muted-foreground">{r.no_sj || r.no_so}</div>
                    </td>
                    <td className="py-2.5">
                      <div className="font-medium">{r.kode_customer} {r.nama_customer}</div>
                      <div className="text-[11px] text-muted-foreground max-w-xs truncate">{r.keterangan}</div>
                    </td>
                    <td className="py-2.5">{r.termin}</td>
                    <td className="py-2.5"><StatusBadge status={r.status_dok} /></td>
                    <td className="py-2.5 text-right font-medium">{formatRp(r.total_neto)}</td>
                    <td className="py-2.5 text-right space-x-1 whitespace-nowrap">
                      {r.status_dok === "DIPESAN" && role === "ROLE_WH" && (
                        <Button size="sm" onClick={() => setConfirmKirim(r)}>
                          <Truck className="h-3.5 w-3.5" /> Kirim (SJ)
                        </Button>
                      )}
                      {(r.status_dok === "TERKIRIM" || r.status_dok === "PARSIAL") && r.sisa_piutang > 0 && role === "ROLE_CASHIER" && (
                        <Button
                          size="sm"
                          onClick={() => {
                            setSelectedTrx(r)
                            setBayarNominal(r.sisa_piutang)
                            setModalMode("bayar")
                          }}
                        >
                          <Banknote className="h-3.5 w-3.5" /> Terima (BKM)
                        </Button>
                      )}
                      {(r.status_dok === "TERKIRIM" || r.status_dok === "PARSIAL") && r.sisa_piutang > 0 && (role === "ROLE_SALES" || role === "ROLE_WH") && (
                        <Button
                          size="sm"
                          variant="outline"
                          onClick={() => {
                            setSelectedTrx(r)
                            setReturNilai(Math.min(1000000, r.sisa_piutang))
                            setReturHpp(Math.min(600000, r.sisa_piutang))
                            setModalMode("retur")
                          }}
                        >
                          <RotateCcw className="h-3.5 w-3.5" /> Retur (MK)
                        </Button>
                      )}
                      <Button
                        size="sm"
                        variant="ghost"
                        onClick={() =>
                          setPrintDoc({
                            title: r.status_dok === "LUNAS" ? "Bukti Kas Masuk / Faktur Penjualan" : "Faktur Penjualan & Surat Jalan",
                            docNo: r.no_faktur || r.no_so,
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

      {(tab === "so" || tab === "tunai") && (
        <div className="grid gap-5 lg:grid-cols-2">
          <Card>
            <CardHeader>
              <CardTitle>{tab === "tunai" ? "Cash Sales (Khusus ROLE_CASHIER)" : "Buat Sales Order Kredit (ROLE_SALES)"}</CardTitle>
            </CardHeader>
            <CardContent>
              <form onSubmit={submitSale} className="space-y-3.5">
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  {tab === "so" && (
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Pelanggan</label>
                      <Select value={custId} onChange={(e) => setCustId(Number(e.target.value))}>
                        {customers.filter((c) => c.customer_id !== 20).map((c) => (
                          <option key={c.customer_id} value={c.customer_id}>
                            {c.kode_customer} - {c.nama_customer} ({c.termin})
                          </option>
                        ))}
                      </Select>
                    </div>
                  )}
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Tanggal</label>
                    <Input type="date" value={tanggal} onChange={(e) => setTanggal(e.target.value)} />
                  </div>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Item SKU (Stok Tersedia)</label>
                  <Select
                    value={skuId}
                    onChange={(e) => {
                      const id = Number(e.target.value)
                      setSkuId(id)
                      const found = items.find((i) => i.sku_id === id)
                      if (found) setHargaJual(found.harga_jual)
                    }}
                  >
                    {items.map((i) => (
                      <option key={i.sku_id} value={i.sku_id}>
                        {i.kode_sku} - {i.nama_item} (Stok: {i.stok_total} | {i.metode_valuasi})
                      </option>
                    ))}
                  </Select>
                </div>
                <div className="grid grid-cols-1 sm:grid-cols-3 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Qty Jual</label>
                    <Input type="number" min={1} value={qty} onChange={(e) => setQty(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Harga Jual Satuan</label>
                    <Input type="number" min={100} value={hargaJual} onChange={(e) => setHargaJual(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Batch (Selective)</label>
                    <Input value={batchSeri} onChange={(e) => setBatchSeri(e.target.value)} placeholder="Opsional" />
                  </div>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Keterangan</label>
                  <Input value={ket} onChange={(e) => setKet(e.target.value)} />
                </div>
                <Button type="submit" className="w-full">
                  {tab === "tunai" ? "Proses Cash Sales & Hitung HPP" : "Simpan Sales Order (DIPESAN)"}
                </Button>
              </form>
            </CardContent>
          </Card>

          <JournalPreview
            title={tab === "tunai" ? "Pratinjau Jurnal Cash Sales" : "Pratinjau Jurnal Saat Pengiriman (SJ)"}
            lines={salePreviewLines}
          />
        </div>
      )}

      {tab === "oportunitas" && (
        <Card className="max-w-2xl">
          <CardHeader>
            <CardTitle className="flex items-center gap-2">
              <Calculator className="h-5 w-5 text-primary" /> Kalkulator Biaya Oportunitas Diskon (Evaluasi C-05 — J-14)
            </CardTitle>
          </CardHeader>
          <CardContent className="space-y-4">
            <div className="grid grid-cols-2 sm:grid-cols-4 gap-3">
              <div className="space-y-1">
                <label className="text-xs font-medium">Diskon (%)</label>
                <Input type="number" step="0.1" value={opDiskon} onChange={(e) => setOpDiskon(Number(e.target.value))} />
              </div>
              <div className="space-y-1">
                <label className="text-xs font-medium">Masa Diskon (hr)</label>
                <Input type="number" value={opDiscDays} onChange={(e) => setOpDiscDays(Number(e.target.value))} />
              </div>
              <div className="space-y-1">
                <label className="text-xs font-medium">Jatuh Tempo (hr)</label>
                <Input type="number" value={opNetDays} onChange={(e) => setOpNetDays(Number(e.target.value))} />
              </div>
              <div className="space-y-1">
                <label className="text-xs font-medium">Biaya Modal (%/thn)</label>
                <Input type="number" step="0.1" value={opModal} onChange={(e) => setOpModal(Number(e.target.value))} />
              </div>
            </div>
            <Button onClick={calcOportunitas}>Hitung Biaya Efektif Tahunan</Button>
            {opResult && (
              <div className="rounded-xl border bg-muted/40 p-4 space-y-2 text-sm">
                <div className="flex justify-between">
                  <span>Biaya Efektif Tahunan (basis 360 hari):</span>
                  <strong className="text-primary">{opResult.biaya_efektif_360_pct.toFixed(2)}%</strong>
                </div>
                <div className="flex justify-between">
                  <span>Biaya Efektif Tahunan (basis 365 hari):</span>
                  <strong>{opResult.biaya_efektif_365_pct.toFixed(2)}%</strong>
                </div>
                <div className="pt-2 border-t text-xs font-medium">
                  <Badge variant={opResult.ambil_diskon ? "success" : "warning"} className="mb-1">
                    {opResult.ambil_diskon ? "Rekomendasi: AMBIL DISKON" : "Rekomendasi: TUNGGU JATUH TEMPO"}
                  </Badge>
                  <p className="text-muted-foreground mt-1">{opResult.rekomendasi}</p>
                </div>
              </div>
            )}
          </CardContent>
        </Card>
      )}

      <ConfirmDialog
        open={!!confirmKirim}
        title="Konfirmasi Pengiriman & Surat Jalan (SO Arrival)"
        description={`Terbitkan Surat Jalan dan Faktur untuk ${confirmKirim?.no_so} (${confirmKirim?.nama_customer})? Engine C++ akan menghitung HPP (FIFO / Selective / Moving Average) secara otomatis.`}
        confirmLabel="Ya, Kirim & Hitung HPP"
        onConfirm={handleKirimSo}
        onCancel={() => setConfirmKirim(null)}
      />

      {modalMode && selectedTrx && (
        <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/50 p-3 sm:p-4 overflow-y-auto no-print">
          <Card className="w-full max-w-lg max-h-[92vh] overflow-y-auto shadow-xl">
            <CardHeader>
              <CardTitle>
                {modalMode === "bayar" ? `Pembayaran Faktur (BKM) — ${selectedTrx.no_faktur}` : `Retur Penjualan (Memo Kredit) — ${selectedTrx.no_faktur}`}
              </CardTitle>
            </CardHeader>
            <CardContent>
              <form onSubmit={submitModal} className="space-y-3.5">
                <div className="text-xs text-muted-foreground">
                  Pelanggan: <strong>{selectedTrx.nama_customer}</strong> • Termin: <strong>{selectedTrx.termin}</strong> • JT: <strong>{formatTgl(selectedTrx.jatuh_tempo)}</strong> • Sisa: <strong>{formatRp(selectedTrx.sisa_piutang)}</strong>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Tanggal</label>
                  <Input type="date" value={bayarTgl} onChange={(e) => setBayarTgl(e.target.value)} />
                </div>
                {modalMode === "bayar" ? (
                  <>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Nominal Pokok Diterima (Rp)</label>
                      <Input type="number" max={selectedTrx.sisa_piutang} min={1} value={bayarNominal} onChange={(e) => setBayarNominal(Number(e.target.value))} />
                    </div>
                    <JournalPreview lines={bkmPreviewLines} />
                  </>
                ) : (
                  <>
                    <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                      <div className="space-y-1">
                        <label className="text-xs font-medium">Nilai Retur Jual (Rp)</label>
                        <Input type="number" max={selectedTrx.sisa_piutang} min={1} value={returNilai} onChange={(e) => setReturNilai(Number(e.target.value))} />
                      </div>
                      <div className="space-y-1">
                        <label className="text-xs font-medium">Nilai HPP Balik (Rp)</label>
                        <Input type="number" min={1} value={returHpp} onChange={(e) => setReturHpp(Number(e.target.value))} />
                      </div>
                    </div>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Alasan</label>
                      <Input value={returAlasan} onChange={(e) => setReturAlasan(e.target.value)} />
                    </div>
                    <JournalPreview
                      lines={[
                        { kode_akun: "4.1.3.01", nama_akun: "Retur Penjualan", debit: returNilai, kredit: 0 },
                        { kode_akun: "1.1.2.01", nama_akun: "Piutang Dagang", debit: 0, kredit: returNilai },
                        { kode_akun: "1.1.3.02", nama_akun: "Persediaan", debit: returHpp, kredit: 0 },
                        { kode_akun: "5.1.1.01", nama_akun: "Harga Pokok Penjualan", debit: 0, kredit: returHpp },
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
              <div><strong>Pelanggan:</strong> {printDoc.data.kode_customer} {printDoc.data.nama_customer}</div>
              <div><strong>Tanggal:</strong> {formatTgl(printDoc.data.tanggal)}</div>
              <div><strong>No. Faktur / SO:</strong> {printDoc.data.no_faktur || printDoc.data.no_so}</div>
              <div><strong>Surat Jalan / Termin:</strong> {printDoc.data.no_sj || "-"} • {printDoc.data.termin}</div>
            </div>
            <table className="w-full border-collapse border text-xs">
              <thead>
                <tr className="bg-slate-100">
                  <th className="border p-2 text-left">Keterangan</th>
                  <th className="border p-2 text-right">Bruto</th>
                  <th className="border p-2 text-right">Retur / Diskon</th>
                  <th className="border p-2 text-right">Denda</th>
                  <th className="border p-2 text-right">Total Neto</th>
                </tr>
              </thead>
              <tbody>
                <tr>
                  <td className="border p-2">{printDoc.data.keterangan}</td>
                  <td className="border p-2 text-right">{formatRp(printDoc.data.subtotal)}</td>
                  <td className="border p-2 text-right">{formatRp((printDoc.data.retur_total || 0) + (printDoc.data.diskon_diberikan || 0))}</td>
                  <td className="border p-2 text-right">{formatRp(printDoc.data.denda_diterima || 0)}</td>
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

