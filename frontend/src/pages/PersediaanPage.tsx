import React, { useEffect, useState } from "react"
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
  Input,
  Select,
  StatusBadge,
} from "@/components/ui"
import { JournalPreview } from "@/components/JournalPreview"
import { PrintModal } from "@/components/PrintModal"
import { CheckCircle, Printer, Wrench, ClipboardCheck } from "lucide-react"

export function PersediaanPage() {
  const { user, toast } = useAuth()
  const [tab, setTab] = useState<"kartu" | "spk" | "opname">("kartu")
  const [items, setItems] = useState<any[]>([])
  const [selectedSku, setSelectedSku] = useState<number>(6)
  const [kartu, setKartu] = useState<any>({ mutasi: [], layers: [] })
  const [spkList, setSpkList] = useState<any[]>([])
  const [opnameList, setOpnameList] = useState<any[]>([])

  // Form SPK / SPB
  const [spkPelanggan, setSpkPelanggan] = useState("SD Negeri 01 Surakarta")
  const [spkDesk, setSpkDesk] = useState("Bordir badge seragam & reparasi sol sepatu")
  const [spkNilai, setSpkNilai] = useState(1500000)
  const [spbNilai, setSpbNilai] = useState(750000)
  const [spbDesk, setSpbDesk] = useState("Pemakaian sol karet, lem & benang bordir")
  const [tanggal, setTanggal] = useState("2026-11-26")

  // Form Stock Opname
  const [opSku, setOpSku] = useState<number>(13)
  const [opFisik, setOpFisik] = useState<number>(38)
  const [opKet, setOpKet] = useState("Hasil hitung fisik gudang akhir bulan")
  const [printOpn, setPrintOpn] = useState<any>(null)

  const loadAll = async (sku = selectedSku) => {
    try {
      const [it, ks, sp, op] = await Promise.all([
        apiFetch("/api/master/items"),
        apiFetch(`/api/persediaan/kartu-stok?sku_id=${sku}`),
        apiFetch("/api/persediaan/spk"),
        apiFetch("/api/persediaan/opname"),
      ])
      setItems(it.data || [])
      setKartu(ks)
      setSpkList(sp.data || [])
      setOpnameList(op.data || [])
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  useEffect(() => {
    loadAll(selectedSku)
  }, [selectedSku])

  const selectedItemObj = items.find((i) => i.sku_id === selectedSku)
  const opItemObj = items.find((i) => i.sku_id === opSku)
  const opSelisihQty = opItemObj ? opFisik - opItemObj.stok_total : 0
  const opUnitCost = opItemObj && opItemObj.stok_total > 0 ? Math.round(opItemObj.nilai_total / opItemObj.stok_total) : (opItemObj?.hpp_standar || 0)
  const opSelisihNilai = Math.abs(opSelisihQty * opUnitCost)

  const submitSpk = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/persediaan/spk", {
        method: "POST",
        body: JSON.stringify({ tanggal, nama_pelanggan: spkPelanggan, deskripsi: spkDesk, nilai_jasa: spkNilai }),
      })
      toast("success", `SPK ${res.no_spk} dibuat (Status PROSES)`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const selesaiSpk = async (prodId: number) => {
    try {
      const res = await apiFetch<any>(`/api/persediaan/spk/${prodId}/selesai`, {
        method: "POST",
        body: JSON.stringify({ tanggal: "2026-11-28" }),
      })
      toast("success", `${res.no_spk} selesai! Pendapatan jasa dicatat (${res.no_bukti})`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const submitSpb = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/persediaan/spb", {
        method: "POST",
        body: JSON.stringify({ tanggal, nilai_bahan: spbNilai, deskripsi: spbDesk }),
      })
      toast("success", `SPB ${res.no_spb} dicatat & jurnal pemakaian bahan diposting`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const submitOpname = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/persediaan/opname", {
        method: "POST",
        body: JSON.stringify({ tanggal: "2026-11-30", sku_id: opSku, qty_fisik: opFisik, keterangan: opKet }),
      })
      toast("success", `Draft Stock Opname ${res.no_opname} tersimpan (menunggu approval ACC)`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const approveOpname = async (id: number) => {
    try {
      const res = await apiFetch<any>(`/api/persediaan/opname/${id}/approve`, { method: "POST" })
      toast("success", `Opname ${res.no_opname} disetujui & jurnal penyesuaian diposting`)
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
          <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Persediaan, Reparasi &amp; Stock Opname (UC-04)</h1>
          <p className="text-sm text-muted-foreground">
            Kartu Stok Digital (Selective Costing, FIFO, Moving Average), SPK Jasa, SPB Bahan &amp; Berita Acara Opname (OPN-)
          </p>
        </div>
        <div className="flex gap-2">
          <Button size="sm" variant={tab === "kartu" ? "default" : "outline"} onClick={() => setTab("kartu")}>
            Kartu Stok &amp; Layer
          </Button>
          <Button size="sm" variant={tab === "spk" ? "default" : "outline"} onClick={() => setTab("spk")}>
            SPK Reparasi/Bordir &amp; SPB
          </Button>
          <Button size="sm" variant={tab === "opname" ? "default" : "outline"} onClick={() => setTab("opname")}>
            Stock Opname (OPN-)
          </Button>
        </div>
      </div>

      {tab === "kartu" && (
        <div className="space-y-4">
          <Card>
            <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
              <div>
                <CardTitle>Kartu Stok Digital per SKU</CardTitle>
                {selectedItemObj && (
                  <p className="text-xs text-muted-foreground mt-1">
                    Metode: <strong>{selectedItemObj.metode_valuasi}</strong> • Akun: <strong>{selectedItemObj.kode_akun_persediaan}</strong> • Stok: <strong>{selectedItemObj.stok_total}</strong> • ROP: <strong>{selectedItemObj.rop}</strong> • Nilai: <strong>{formatRp(selectedItemObj.nilai_total)}</strong>
                  </p>
                )}
              </div>
              <div className="flex flex-col sm:flex-row gap-2 items-stretch sm:items-center">
                <Select value={selectedSku} onChange={(e) => setSelectedSku(Number(e.target.value))} className="w-full sm:w-72">
                  {items.map((i) => (
                    <option key={i.sku_id} value={i.sku_id}>
                      {i.kode_sku} - {i.nama_item} ({i.metode_valuasi})
                    </option>
                  ))}
                </Select>
                <Button size="sm" variant="outline" onClick={() => window.print()}>
                  <Printer className="h-4 w-4" /> Cetak Kartu
                </Button>
              </div>
            </CardHeader>
            <CardContent className="grid gap-5 lg:grid-cols-3">
              <div className="lg:col-span-2 overflow-x-auto">
                <div className="text-xs font-semibold mb-2">Mutasi Kartu Stok</div>
                <table className="w-full text-xs">
                  <thead>
                    <tr className="border-b text-muted-foreground">
                      <th className="py-1.5 text-left">Tanggal</th>
                      <th className="py-1.5 text-left">No. Bukti</th>
                      <th className="py-1.5 text-left">Jenis</th>
                      <th className="py-1.5 text-right">Masuk</th>
                      <th className="py-1.5 text-right">Keluar</th>
                      <th className="py-1.5 text-right">Harga/Unit</th>
                      <th className="py-1.5 text-right">Saldo Qty</th>
                      <th className="py-1.5 text-right">Saldo Nilai</th>
                    </tr>
                  </thead>
                  <tbody>
                    {(kartu.mutasi || []).map((m: any) => (
                      <tr key={m.kartu_id} className="border-b">
                        <td className="py-1.5">{formatTgl(m.tanggal)}</td>
                        <td className="py-1.5 font-mono">{m.no_bukti}</td>
                        <td className="py-1.5"><Badge variant="outline">{m.jenis_mutasi}</Badge></td>
                        <td className="py-1.5 text-right text-emerald-600">{m.qty_masuk || "-"}</td>
                        <td className="py-1.5 text-right text-rose-600">{m.qty_keluar || "-"}</td>
                        <td className="py-1.5 text-right">{formatRp(m.harga_satuan)}</td>
                        <td className="py-1.5 text-right font-semibold">{m.saldo_qty}</td>
                        <td className="py-1.5 text-right font-semibold">{formatRp(m.saldo_nilai)}</td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>

              <div>
                <div className="text-xs font-semibold mb-2">Antrean Layer Stok Aktif</div>
                <div className="space-y-2">
                  {(kartu.layers || []).map((l: any) => (
                    <div key={l.layer_id} className="rounded-lg border p-2.5 text-xs space-y-1">
                      <div className="flex justify-between font-semibold">
                        <span className="font-mono">{l.batch_seri || `Layer #${l.layer_id}`}</span>
                        <span>{l.qty_sisa} / {l.qty_awal} unit</span>
                      </div>
                      <div className="flex justify-between text-muted-foreground">
                        <span>Masuk: {formatTgl(l.tgl_masuk)}</span>
                        <span>HPP: {formatRp(l.harga_pokok)}</span>
                      </div>
                    </div>
                  ))}
                </div>
              </div>
            </CardContent>
          </Card>
        </div>
      )}

      {tab === "spk" && (
        <div className="grid gap-5 lg:grid-cols-2">
          <div className="space-y-4">
            <Card>
              <CardHeader><CardTitle className="flex items-center gap-2"><Wrench className="h-4 w-4" /> Buat SPK Jasa Reparasi &amp; Bordir</CardTitle></CardHeader>
              <CardContent>
                <form onSubmit={submitSpk} className="space-y-3">
                  <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Pelanggan</label>
                      <Input value={spkPelanggan} onChange={(e) => setSpkPelanggan(e.target.value)} required />
                    </div>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Tanggal</label>
                      <Input type="date" value={tanggal} onChange={(e) => setTanggal(e.target.value)} />
                    </div>
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Deskripsi Pekerjaan</label>
                    <Input value={spkDesk} onChange={(e) => setSpkDesk(e.target.value)} required />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Nilai Jasa (Rp)</label>
                    <Input type="number" min={1000} value={spkNilai} onChange={(e) => setSpkNilai(Number(e.target.value))} />
                  </div>
                  <JournalPreview
                    title="Jurnal Saat SPK Diselesaikan"
                    lines={[
                      { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: spkNilai, kredit: 0 },
                      { kode_akun: "4.1.2.01", nama_akun: "Pendapatan Jasa Reparasi & Bordir", debit: 0, kredit: spkNilai },
                    ]}
                  />
                  <Button type="submit" className="w-full">Buat SPK (Status PROSES)</Button>
                </form>
              </CardContent>
            </Card>

            <Card>
              <CardHeader><CardTitle>Surat Permintaan Bahan (SPB) Perlengkapan</CardTitle></CardHeader>
              <CardContent>
                <form onSubmit={submitSpb} className="space-y-3">
                  <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Deskripsi Bahan</label>
                      <Input value={spbDesk} onChange={(e) => setSpbDesk(e.target.value)} />
                    </div>
                    <div className="space-y-1">
                      <label className="text-xs font-medium">Nilai Pemakaian (Rp)</label>
                      <Input type="number" min={1000} value={spbNilai} onChange={(e) => setSpbNilai(Number(e.target.value))} />
                    </div>
                  </div>
                  <JournalPreview
                    lines={[
                      { kode_akun: "6.1.5.01", nama_akun: "Beban Perlengkapan", debit: spbNilai, kredit: 0 },
                      { kode_akun: "1.1.4.01", nama_akun: "Perlengkapan Toko & Reparasi", debit: 0, kredit: spbNilai },
                    ]}
                  />
                  <Button type="submit" variant="secondary" className="w-full">Catat Pemakaian Bahan (SPB)</Button>
                </form>
              </CardContent>
            </Card>
          </div>

          <Card>
            <CardHeader><CardTitle>Daftar SPK Reparasi/Bordir &amp; SPB Bahan</CardTitle></CardHeader>
            <CardContent className="overflow-x-auto">
              <table className="w-full text-xs">
                <thead>
                  <tr className="border-b text-muted-foreground">
                    <th className="py-2 text-left">Tanggal</th>
                    <th className="py-2 text-left">No. SPK/SPB</th>
                    <th className="py-2 text-left">Deskripsi</th>
                    <th className="py-2 text-right">Nilai</th>
                    <th className="py-2 text-right">Status / Aksi</th>
                  </tr>
                </thead>
                <tbody>
                  {spkList.map((s) => (
                    <tr key={s.prod_id} className="border-b">
                      <td className="py-2">{formatTgl(s.tanggal)}</td>
                      <td className="py-2 font-mono font-semibold">{s.no_spb || s.no_spk}</td>
                      <td className="py-2">{s.deskripsi}</td>
                      <td className="py-2 text-right font-medium">{formatRp(s.nilai_jasa || s.nilai_bahan)}</td>
                      <td className="py-2 text-right">
                        {s.status_spk === "PROSES" && role === "ROLE_WH" ? (
                          <Button size="sm" onClick={() => selesaiSpk(s.prod_id)}>
                            <CheckCircle className="h-3.5 w-3.5" /> Selesai
                          </Button>
                        ) : (
                          <StatusBadge status={s.status_spk} />
                        )}
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </CardContent>
          </Card>
        </div>
      )}

      {tab === "opname" && (
        <div className="grid gap-5 lg:grid-cols-2">
          <Card>
            <CardHeader>
              <CardTitle className="flex items-center gap-2">
                <ClipboardCheck className="h-4 w-4" /> Input Stock Opname (Prefix OPN-)
              </CardTitle>
            </CardHeader>
            <CardContent>
              <form onSubmit={submitOpname} className="space-y-3.5">
                <div className="space-y-1">
                  <label className="text-xs font-medium">Pilih SKU</label>
                  <Select value={opSku} onChange={(e) => setOpSku(Number(e.target.value))}>
                    {items.map((i) => (
                      <option key={i.sku_id} value={i.sku_id}>
                        {i.kode_sku} - {i.nama_item} (Stok Sistem: {i.stok_total})
                      </option>
                    ))}
                  </Select>
                </div>
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Qty Fisik Gudang</label>
                    <Input type="number" min={0} value={opFisik} onChange={(e) => setOpFisik(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Selisih Qty / Nilai</label>
                    <div className="h-9 flex items-center px-3 rounded-lg border bg-muted text-xs font-semibold">
                      {opSelisihQty} unit ({formatRp(opSelisihNilai)})
                    </div>
                  </div>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Catatan Berita Acara</label>
                  <Input value={opKet} onChange={(e) => setOpKet(e.target.value)} />
                </div>
                {opSelisihNilai > 0 && (
                  <JournalPreview
                    title="Pratinjau Jurnal Saat Disetujui ACC"
                    lines={
                      opSelisihQty < 0
                        ? [
                            { kode_akun: "5.1.3.01", nama_akun: "Selisih Penyesuaian Persediaan", debit: opSelisihNilai, kredit: 0 },
                            { kode_akun: opItemObj?.kode_akun_persediaan || "1.1.3.03", nama_akun: "Persediaan", debit: 0, kredit: opSelisihNilai },
                          ]
                        : [
                            { kode_akun: opItemObj?.kode_akun_persediaan || "1.1.3.03", nama_akun: "Persediaan", debit: opSelisihNilai, kredit: 0 },
                            { kode_akun: "5.1.3.01", nama_akun: "Selisih Penyesuaian Persediaan", debit: 0, kredit: opSelisihNilai },
                          ]
                    }
                  />
                )}
                <Button type="submit" className="w-full">Simpan Draft Opname (OPN-)</Button>
              </form>
            </CardContent>
          </Card>

          <Card>
            <CardHeader><CardTitle>Daftar Berita Acara Stock Opname</CardTitle></CardHeader>
            <CardContent className="overflow-x-auto">
              <table className="w-full text-xs">
                <thead>
                  <tr className="border-b text-muted-foreground">
                    <th className="py-2 text-left">No. Bukti</th>
                    <th className="py-2 text-left">SKU / Akun</th>
                    <th className="py-2 text-right">Sistem / Fisik</th>
                    <th className="py-2 text-right">Selisih Nilai</th>
                    <th className="py-2 text-right">Aksi</th>
                  </tr>
                </thead>
                <tbody>
                  {opnameList.map((o) => (
                    <tr key={o.opname_id} className="border-b">
                      <td className="py-2 font-mono font-semibold">{o.no_opname}</td>
                      <td className="py-2">{o.kode_sku} ({o.kode_akun_persediaan})</td>
                      <td className="py-2 text-right">{o.qty_sistem} / {o.qty_fisik}</td>
                      <td className="py-2 text-right font-medium">{formatRp(o.selisih_nilai)}</td>
                      <td className="py-2 text-right space-x-1">
                        {o.status_opname === "DRAFT" && role === "ROLE_ACC" ? (
                          <Button size="sm" onClick={() => approveOpname(o.opname_id)}>Approve</Button>
                        ) : (
                          <StatusBadge status={o.status_opname} />
                        )}
                        <Button size="sm" variant="ghost" onClick={() => setPrintOpn(o)}>
                          <Printer className="h-3.5 w-3.5" />
                        </Button>
                      </td>
                    </tr>
                  ))}
                </tbody>
              </table>
            </CardContent>
          </Card>
        </div>
      )}

      <PrintModal
        open={!!printOpn}
        title="Berita Acara Stock Opname"
        docNo={printOpn?.no_opname}
        onClose={() => setPrintOpn(null)}
      >
        {printOpn && (
          <div className="space-y-2 text-xs">
            <p><strong>Tanggal:</strong> {formatTgl(printOpn.tanggal)} • <strong>Akun Persediaan:</strong> {printOpn.kode_akun_persediaan}</p>
            <p><strong>Qty Sistem:</strong> {printOpn.qty_sistem} • <strong>Qty Fisik:</strong> {printOpn.qty_fisik} • <strong>Selisih Qty:</strong> {printOpn.selisih_qty}</p>
            <p><strong>Selisih Nilai:</strong> {formatRp(printOpn.selisih_nilai)} • <strong>Status:</strong> {printOpn.status_opname}</p>
            <p><strong>Keterangan:</strong> {printOpn.keterangan}</p>
          </div>
        )}
      </PrintModal>
    </div>
  )
}

