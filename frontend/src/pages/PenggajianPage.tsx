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
import { JournalPreview, PreviewLine } from "@/components/JournalPreview"
import { PrintModal } from "@/components/PrintModal"
import { Printer, Clock, Wallet } from "lucide-react"

export function PenggajianPage() {
  const { user, toast } = useAuth()
  const [karyawan, setKaryawan] = useState<any[]>([])
  const [data, setData] = useState<any>({ absensi: [], penggajian: [], utang_gaji: [] })

  // Form Absensi (ROLE_HR)
  const [karId, setKarId] = useState(1)
  const [jamKerja, setJamKerja] = useState(160)
  const [hariHadir, setHariHadir] = useState(25)
  const [absTgl, setAbsTgl] = useState("2026-11-28")

  // Form Payroll (TUNAI / AKRUAL / PELUNASAN)
  const [jenisProses, setJenisProses] = useState<"TUNAI" | "AKRUAL" | "PELUNASAN">("TUNAI")
  const [upahPerajin, setUpahPerajin] = useState(10000000)
  const [gajiStaf, setGajiStaf] = useState(18000000)
  const [utangGajiId, setUtangGajiId] = useState<number>(0)
  const [payTgl, setPayTgl] = useState("2026-11-28")
  const [payKet, setPayKet] = useState("Penggajian perajin & staf bulan berjalan")
  const [printSlip, setPrintSlip] = useState<any>(null)

  const loadAll = async () => {
    try {
      const [k, p] = await Promise.all([apiFetch("/api/master/karyawan"), apiFetch("/api/penggajian")])
      setKaryawan(k.data || [])
      setData(p)
      const openUtang = (p.utang_gaji || []).find((u: any) => u.status_lunas === "TERBUKA")
      if (openUtang) setUtangGajiId(openUtang.utang_gaji_id)
    } catch (e: any) {
      toast("error", e.message)
    }
  }

  useEffect(() => {
    loadAll()
  }, [])

  const selectedKar = karyawan.find((k) => k.karyawan_id === karId)
  const previewLines: PreviewLine[] = (() => {
    const tot = upahPerajin + gajiStaf
    if (tot <= 0 && jenisProses !== "PELUNASAN") return []
    if (jenisProses === "TUNAI") {
      return [
        { kode_akun: "6.1.1.01", nama_akun: "Beban Gaji dan Upah", debit: tot, kredit: 0 },
        { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: 0, kredit: tot },
      ]
    }
    if (jenisProses === "AKRUAL") {
      return [
        { kode_akun: "6.1.1.01", nama_akun: "Beban Gaji dan Upah", debit: tot, kredit: 0 },
        { kode_akun: "2.1.2.01", nama_akun: "Utang Gaji dan Upah", debit: 0, kredit: tot },
      ]
    }
    return [
      { kode_akun: "2.1.2.01", nama_akun: "Utang Gaji dan Upah", debit: tot || 10000000, kredit: 0 },
      { kode_akun: "1.1.1.01", nama_akun: "Kas dan Bank", debit: 0, kredit: tot || 10000000 },
    ]
  })()

  const submitAbsensi = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/penggajian/absensi", {
        method: "POST",
        body: JSON.stringify({
          karyawan_id: karId,
          tanggal: absTgl,
          jam_kerja: jamKerja,
          hari_hadir: hariHadir,
        }),
      })
      toast("success", `Absensi tercatat! Upah dihitung: ${formatRp(res.upah_dihitung)}`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const submitPayroll = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      const res = await apiFetch<any>("/api/penggajian/hitung", {
        method: "POST",
        body: JSON.stringify({
          jenis_proses: jenisProses,
          tanggal: payTgl,
          total_upah_perajin: upahPerajin,
          total_gaji_staf: gajiStaf,
          utang_gaji_id: utangGajiId,
          keterangan: payKet,
        }),
      })
      toast("success", `Payroll ${res.no_bukti} (${formatRp(res.total_beban)}) berhasil diposting`)
      loadAll()
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const role = user?.role_code || ""

  return (
    <div className="space-y-5">
      <div>
        <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Subsistem Pengupahan &amp; Penggajian (Gambar 4)</h1>
        <p className="text-sm text-muted-foreground">
          Kartu Jam Kerja Perajin &amp; Presensi Staf (ROLE_HR), serta Beban Gaji Tunggal (6.1.1.01): Bayar Tunai, Akrual Utang &amp; Pelunasan
        </p>
      </div>

      <div className="grid gap-5 lg:grid-cols-2">
        <Card>
          <CardHeader>
            <CardTitle className="flex items-center gap-2"><Clock className="h-4 w-4" /> Input Kartu Jam Kerja &amp; Presensi (ROLE_HR)</CardTitle>
          </CardHeader>
          <CardContent>
            <form onSubmit={submitAbsensi} className="space-y-3">
              <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                <div className="space-y-1">
                  <label className="text-xs font-medium">Karyawan</label>
                  <Select value={karId} onChange={(e) => setKarId(Number(e.target.value))}>
                    {karyawan.map((k) => (
                      <option key={k.karyawan_id} value={k.karyawan_id}>
                        {k.nik} - {k.nama} ({k.tipe})
                      </option>
                    ))}
                  </Select>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Tanggal</label>
                  <Input type="date" value={absTgl} onChange={(e) => setAbsTgl(e.target.value)} />
                </div>
              </div>
              {selectedKar?.tipe === "PERAJIN" ? (
                <div className="space-y-1">
                  <label className="text-xs font-medium">Jam Kerja Perajin (Tarif: {formatRp(selectedKar.tarif_jam)}/jam)</label>
                  <Input type="number" min={1} value={jamKerja} onChange={(e) => setJamKerja(Number(e.target.value))} />
                </div>
              ) : (
                <div className="space-y-1">
                  <label className="text-xs font-medium">Hari Hadir Staf (Gaji Tetap: {formatRp(selectedKar?.gaji_tetap || 0)}/25 hr)</label>
                  <Input type="number" min={1} max={31} value={hariHadir} onChange={(e) => setHariHadir(Number(e.target.value))} />
                </div>
              )}
              <Button type="submit" className="w-full" disabled={role !== "ROLE_HR"}>
                {role === "ROLE_HR" ? "Simpan Presensi & Hitung Upah" : "Khusus ROLE_HR"}
              </Button>
            </form>
          </CardContent>
        </Card>

        <Card>
          <CardHeader>
            <CardTitle className="flex items-center gap-2"><Wallet className="h-4 w-4" /> Proses &amp; Posting Jurnal Payroll</CardTitle>
          </CardHeader>
          <CardContent>
            <form onSubmit={submitPayroll} className="space-y-3">
              <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                <div className="space-y-1">
                  <label className="text-xs font-medium">Jenis Proses Payroll</label>
                  <Select value={jenisProses} onChange={(e) => setJenisProses(e.target.value as any)}>
                    <option value="TUNAI">Bayar Langsung (Tunai)</option>
                    <option value="AKRUAL">Akrual Utang Gaji (2.1.2.01)</option>
                    <option value="PELUNASAN">Pelunasan Utang Gaji</option>
                  </Select>
                </div>
                <div className="space-y-1">
                  <label className="text-xs font-medium">Tanggal</label>
                  <Input type="date" value={payTgl} onChange={(e) => setPayTgl(e.target.value)} />
                </div>
              </div>
              {jenisProses === "PELUNASAN" ? (
                <div className="space-y-1">
                  <label className="text-xs font-medium">Utang Gaji Terbuka</label>
                  <Select value={utangGajiId} onChange={(e) => setUtangGajiId(Number(e.target.value))}>
                    <option value={0}>Input Nominal Manual</option>
                    {(data.utang_gaji || []).filter((u: any) => u.status_lunas === "TERBUKA").map((u: any) => (
                      <option key={u.utang_gaji_id} value={u.utang_gaji_id}>
                        {u.no_bukti} — Sisa {formatRp(u.sisa_utang)}
                      </option>
                    ))}
                  </Select>
                </div>
              ) : (
                <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Upah Perajin (Rp)</label>
                    <Input type="number" min={0} value={upahPerajin} onChange={(e) => setUpahPerajin(Number(e.target.value))} />
                  </div>
                  <div className="space-y-1">
                    <label className="text-xs font-medium">Gaji Staf (Rp)</label>
                    <Input type="number" min={0} value={gajiStaf} onChange={(e) => setGajiStaf(Number(e.target.value))} />
                  </div>
                </div>
              )}
              <div className="space-y-1">
                <label className="text-xs font-medium">Keterangan</label>
                <Input value={payKet} onChange={(e) => setPayKet(e.target.value)} />
              </div>
              <JournalPreview lines={previewLines} />
              <Button type="submit" className="w-full">Simpan &amp; Posting Jurnal Penggajian</Button>
            </form>
          </CardContent>
        </Card>
      </div>

      <Card>
        <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-2">
          <CardTitle>Daftar Penggajian &amp; Slip Gaji</CardTitle>
          <Button size="sm" variant="outline" onClick={() => window.print()}>
            <Printer className="h-4 w-4" /> Cetak Daftar Gaji
          </Button>
        </CardHeader>
        <CardContent className="overflow-x-auto">
          <table className="w-full text-xs">
            <thead>
              <tr className="border-b text-muted-foreground">
                <th className="py-2 text-left">Tanggal</th>
                <th className="py-2 text-left">No. Bukti</th>
                <th className="py-2 text-left">Jenis Proses</th>
                <th className="py-2 text-right">Upah Perajin</th>
                <th className="py-2 text-right">Gaji Staf</th>
                <th className="py-2 text-right">Total Beban (6.1.1.01)</th>
                <th className="py-2 text-right">Slip</th>
              </tr>
            </thead>
            <tbody>
              {(data.penggajian || []).map((g: any) => (
                <tr key={g.gaji_id} className="border-b">
                  <td className="py-2">{formatTgl(g.tanggal)}</td>
                  <td className="py-2 font-mono font-semibold">{g.no_bukti}</td>
                  <td className="py-2"><Badge variant="outline">{g.jenis_proses}</Badge></td>
                  <td className="py-2 text-right">{formatRp(g.total_upah_perajin)}</td>
                  <td className="py-2 text-right">{formatRp(g.total_gaji_staf)}</td>
                  <td className="py-2 text-right font-bold">{formatRp(g.total_beban)}</td>
                  <td className="py-2 text-right">
                    <Button size="sm" variant="ghost" onClick={() => setPrintSlip(g)}>
                      <Printer className="h-3.5 w-3.5" />
                    </Button>
                  </td>
                </tr>
              ))}
            </tbody>
          </table>
        </CardContent>
      </Card>

      <PrintModal
        open={!!printSlip}
        title="Slip Pembayaran Gaji & Upah"
        docNo={printSlip?.no_bukti}
        onClose={() => setPrintSlip(null)}
      >
        {printSlip && (
          <div className="space-y-2 text-xs">
            <p><strong>Tanggal:</strong> {formatTgl(printSlip.tanggal)} • <strong>Jenis:</strong> {printSlip.jenis_proses}</p>
            <table className="w-full border-collapse border">
              <tbody>
                <tr><td className="border p-2">Upah Langsung Perajin Reparasi &amp; Bordir</td><td className="border p-2 text-right">{formatRp(printSlip.total_upah_perajin)}</td></tr>
                <tr><td className="border p-2">Gaji Tetap Staf Administrasi, Toko &amp; Gudang</td><td className="border p-2 text-right">{formatRp(printSlip.total_gaji_staf)}</td></tr>
                <tr className="font-bold bg-slate-100"><td className="border p-2">Total Beban Gaji dan Upah (6.1.1.01)</td><td className="border p-2 text-right">{formatRp(printSlip.total_beban)}</td></tr>
              </tbody>
            </table>
            <p className="text-slate-600">{printSlip.keterangan}</p>
          </div>
        )}
      </PrintModal>
    </div>
  )
}

