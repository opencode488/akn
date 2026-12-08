import React, { useEffect, useState } from "react"
import { apiFetch } from "@/lib/api"
import { useAuth } from "@/context/AuthContext"
import { formatRp } from "@/lib/utils"
import { Button, Card, CardContent, CardHeader, CardTitle, ConfirmDialog, Input } from "@/components/ui"
import { Database, Save, AlertCircle } from "lucide-react"

export function PengaturanPage() {
  const { user, refreshMe, toast } = useAuth()
  const [params, setParams] = useState({
    jam_mesin_pakai: 600,
    dasar_penyusutan_mesin: 60000000,
    sda_kg_realisasi: 1000,
    reklasifikasi_utang_bank: 40000000,
    diskon_tunai_p16_18_aktif: false,
  })
  const [logs, setLogs] = useState<any[]>([])
  const [confirmImport, setConfirmImport] = useState(false)

  const loadData = async () => {
    try {
      const p = await apiFetch<any>("/api/pelaporan/parameter")
      setParams({
        jam_mesin_pakai: p.jam_mesin_pakai ?? 600,
        dasar_penyusutan_mesin: p.dasar_penyusutan_mesin ?? 60000000,
        sda_kg_realisasi: p.sda_kg_realisasi ?? 1000,
        reklasifikasi_utang_bank: p.reklasifikasi_utang_bank ?? 40000000,
        diskon_tunai_p16_18_aktif: !!p.diskon_tunai_p16_18_aktif,
      })
      if (user?.role_code === "ROLE_ACC") {
        const l = await apiFetch<any>("/api/pelaporan/log-error")
        setLogs(l.data || [])
      }
    } catch {
      // ignore
    }
  }

  useEffect(() => {
    loadData()
  }, [user?.role_code])

  const saveParams = async (e: React.FormEvent) => {
    e.preventDefault()
    try {
      await apiFetch("/api/pelaporan/parameter", {
        method: "PUT",
        body: JSON.stringify(params),
      })
      toast("success", "Parameter kebijakan & AJP berhasil disimpan.")
    } catch (err: any) {
      toast("error", err.message)
    }
  }

  const runImport = async () => {
    try {
      const res = await apiFetch<any>("/api/pelaporan/import-kronologi", { method: "POST" })
      toast("success", `${res.message} (${res.journals_posted} jurnal diposting)`)
      setConfirmImport(false)
      await refreshMe()
    } catch (err: any) {
      toast("error", err.message)
      setConfirmImport(false)
    }
  }

  const isAcc = user?.role_code === "ROLE_ACC"

  return (
    <div className="space-y-5">
      <div>
        <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Pengaturan Parameter &amp; Data Awal</h1>
        <p className="text-sm text-muted-foreground">
          Konfigurasi parameter AJP akhir periode (Bab 10.6–10.8), pemuatan ulang 56 kejadian kronologi, dan audit log error rollback
        </p>
      </div>

      <div className="grid gap-5 lg:grid-cols-2">
        <Card>
          <CardHeader><CardTitle>Parameter Akhir Periode &amp; Kebijakan (ROLE_ACC)</CardTitle></CardHeader>
          <CardContent>
            <form onSubmit={saveParams} className="space-y-3.5 text-xs">
              <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                <div className="space-y-1">
                  <label className="font-medium">Jam Pemakaian Mesin</label>
                  <Input
                    type="number"
                    value={params.jam_mesin_pakai}
                    onChange={(e) => setParams({ ...params, jam_mesin_pakai: Number(e.target.value) })}
                  />
                </div>
                <div className="space-y-1">
                  <label className="font-medium">Dasar Penyusutan Mesin (Rp)</label>
                  <Input
                    type="number"
                    value={params.dasar_penyusutan_mesin}
                    onChange={(e) => setParams({ ...params, dasar_penyusutan_mesin: Number(e.target.value) })}
                  />
                  <span className="text-[11px] text-muted-foreground block">
                    Default: Rp 60.000.000 (hasil Rp 3.000.000). Jika Rp 72.000.000 (+overhaul): Rp 3.720.000.
                  </span>
                </div>
              </div>

              <div className="grid grid-cols-1 sm:grid-cols-2 gap-3">
                <div className="space-y-1">
                  <label className="font-medium">Realisasi Deplesi SDA (kg)</label>
                  <Input
                    type="number"
                    value={params.sda_kg_realisasi}
                    onChange={(e) => setParams({ ...params, sda_kg_realisasi: Number(e.target.value) })}
                  />
                </div>
                <div className="space-y-1">
                  <label className="font-medium">Reklasifikasi Utang Bank (Asumsi)</label>
                  <Input
                    type="number"
                    value={params.reklasifikasi_utang_bank}
                    onChange={(e) => setParams({ ...params, reklasifikasi_utang_bank: Number(e.target.value) })}
                  />
                </div>
              </div>

              <label className="flex items-center gap-2 rounded-lg border p-3 cursor-pointer">
                <input
                  type="checkbox"
                  checked={params.diskon_tunai_p16_18_aktif}
                  onChange={(e) => setParams({ ...params, diskon_tunai_p16_18_aktif: e.target.checked })}
                />
                <span>
                  Izinkan diskon 2/10 pada pembelian tunai seketika (default nonaktif sesuai laporan Bab 10.8)
                </span>
              </label>

              <Button type="submit" disabled={!isAcc} className="w-full">
                <Save className="h-4 w-4" /> {isAcc ? "Simpan Parameter" : "Khusus ROLE_ACC"}
              </Button>
            </form>
          </CardContent>
        </Card>

        <Card>
          <CardHeader><CardTitle className="flex items-center gap-2"><Database className="h-4 w-4" /> Impor 56 Kejadian Kronologi + Layer Stok Demo</CardTitle></CardHeader>
          <CardContent className="space-y-4 text-xs">
            <p className="text-muted-foreground leading-relaxed">
              Memuat ulang seluruh 56 kejadian kronologi PT RUPA TAPAK (01 Sep – 30 Nov 2026) termasuk asumsi U-16 dan koreksi Bab 10 dalam mode impor laporan, sekaligus mereset periode ke <strong>OPEN</strong> dan mengisi layer stok awal demo senilai <strong>Rp 83.800.000</strong>.
            </p>
            <div className="rounded-lg border bg-muted/40 p-3 space-y-1">
              <div>• Total Neraca Saldo Setelah Penyesuaian: <strong>{formatRp(1553597000)}</strong></div>
              <div>• Laba Bersih SAK EMKM: <strong>{formatRp(25359000)}</strong></div>
              <div>• Total Aset = Liabilitas + Ekuitas: <strong>{formatRp(1247659000)}</strong></div>
            </div>
            <Button variant="outline" disabled={!isAcc} onClick={() => setConfirmImport(true)} className="w-full">
              Muat Ulang Data Awal 56 Kejadian
            </Button>
          </CardContent>
        </Card>
      </div>

      {isAcc && (
        <Card>
          <CardHeader><CardTitle className="flex items-center gap-2"><AlertCircle className="h-4 w-4" /> Log Error Transaksi &amp; Rollback (`tb_log_error`)</CardTitle></CardHeader>
          <CardContent className="overflow-x-auto">
            {logs.length === 0 ? (
              <p className="text-xs text-muted-foreground">Belum ada log error transaksi.</p>
            ) : (
              <table className="w-full text-xs">
                <thead><tr className="border-b text-muted-foreground"><th className="py-1.5 text-left">Waktu</th><th className="py-1.5 text-left">Modul</th><th className="py-1.5 text-left">Pesan Error</th></tr></thead>
                <tbody>
                  {logs.map((l) => (
                    <tr key={l.log_id} className="border-b">
                      <td className="py-1.5 whitespace-nowrap">{l.created_at}</td>
                      <td className="py-1.5 font-mono">{l.modul}</td>
                      <td className="py-1.5 text-rose-600">{l.pesan_error}</td>
                    </tr>
                  ))}
                </tbody>
              </table>
            )}
          </CardContent>
        </Card>
      )}

      <ConfirmDialog
        open={confirmImport}
        title="Muat Ulang 56 Kejadian Kronologi?"
        description="Tindakan ini akan menghapus transaksi percobaan baru dan memulihkan dataset 56 kejadian kronologi + layer stok demo sesuai standar uji penerimaan."
        confirmLabel="Ya, Muat Ulang Dataset"
        danger
        onConfirm={runImport}
        onCancel={() => setConfirmImport(false)}
      />
    </div>
  )
}

