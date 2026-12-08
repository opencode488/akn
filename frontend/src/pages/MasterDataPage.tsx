import { useEffect, useState } from "react"
import { apiFetch } from "@/lib/api"
import { formatRp, formatTgl } from "@/lib/utils"
import { Badge, Button, Card, CardContent, CardHeader, CardTitle, SearchInput } from "@/components/ui"

export function MasterDataPage() {
  const [tab, setTab] = useState<"akun" | "vendor" | "customer" | "item" | "aset" | "mapping">("akun")
  const [search, setSearch] = useState("")
  const [akun, setAkun] = useState<any[]>([])
  const [vendors, setVendors] = useState<any[]>([])
  const [customers, setCustomers] = useState<any[]>([])
  const [items, setItems] = useState<any[]>([])
  const [aset, setAset] = useState<any[]>([])
  const [mapping, setMapping] = useState<any[]>([])

  useEffect(() => {
    Promise.all([
      apiFetch("/api/master/akun"),
      apiFetch("/api/master/vendors"),
      apiFetch("/api/master/customers"),
      apiFetch("/api/master/items"),
      apiFetch("/api/master/aset"),
      apiFetch("/api/master/mapping-akun"),
    ]).then(([a, v, c, i, as, m]) => {
      setAkun(a.data || [])
      setVendors(v.data || [])
      setCustomers(c.data || [])
      setItems(i.data || [])
      setAset(as.data || [])
      setMapping(m.data || [])
    }).catch(() => {})
  }, [])

  const q = search.toLowerCase()

  return (
    <div className="space-y-5">
      <div className="flex flex-wrap items-center justify-between gap-3">
        <div>
          <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Master Data &amp; Bagan Akun</h1>
          <p className="text-sm text-muted-foreground">49 Bagan Akun SAK EMKM, 20 Vendor, 20 Customer, 20 SKU, Aset Tetap &amp; Tabel Mapping Akun</p>
        </div>
        <div className="flex flex-wrap gap-2">
          {[
            ["akun", `Bagan Akun (${akun.length})`],
            ["vendor", `Vendor (${vendors.length})`],
            ["customer", `Customer (${customers.length})`],
            ["item", `Item SKU (${items.length})`],
            ["aset", `Aset Tetap (${aset.length})`],
            ["mapping", `Mapping Event (${mapping.length})`],
          ].map(([k, lbl]) => (
            <Button key={k} size="sm" variant={tab === k ? "default" : "outline"} onClick={() => setTab(k as any)}>
              {lbl}
            </Button>
          ))}
        </div>
      </div>

      <Card>
        <CardHeader className="flex flex-col sm:flex-row sm:items-center sm:justify-between gap-3">
          <CardTitle className="capitalize">Data {tab}</CardTitle>
          <SearchInput value={search} onChange={setSearch} placeholder="Cari kode / nama..." className="w-full sm:w-64" />
        </CardHeader>
        <CardContent className="overflow-x-auto">
          {tab === "akun" && (
            <table className="w-full text-xs">
              <thead><tr className="border-b text-muted-foreground"><th className="py-2 text-left">Kode</th><th className="py-2 text-left">Nama Akun</th><th className="py-2 text-left">Kategori</th><th className="py-2 text-left">Normal</th><th className="py-2 text-left">Keterangan</th></tr></thead>
              <tbody>
                {akun.filter((a) => a.kode_akun.toLowerCase().includes(q) || a.nama_akun.toLowerCase().includes(q)).map((a) => (
                  <tr key={a.kode_akun} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{a.kode_akun}</td>
                    <td className="py-1.5 font-medium">{a.nama_akun}</td>
                    <td className="py-1.5"><Badge variant="outline">{a.kategori}</Badge></td>
                    <td className="py-1.5">{a.saldo_normal}</td>
                    <td className="py-1.5 text-muted-foreground">{a.keterangan}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          )}

          {tab === "vendor" && (
            <table className="w-full text-xs">
              <thead><tr className="border-b text-muted-foreground"><th className="py-2 text-left">Kode</th><th className="py-2 text-left">Nama Vendor</th><th className="py-2 text-left">Termin</th><th className="py-2 text-right">Saldo Utang</th></tr></thead>
              <tbody>
                {vendors.filter((v) => v.kode_vendor.toLowerCase().includes(q) || v.nama_vendor.toLowerCase().includes(q)).map((v) => (
                  <tr key={v.vendor_id} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{v.kode_vendor}</td>
                    <td className="py-1.5 font-medium">{v.nama_vendor}</td>
                    <td className="py-1.5"><Badge variant="outline">{v.termin}</Badge></td>
                    <td className="py-1.5 text-right font-semibold">{formatRp(v.saldo_utang)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          )}

          {tab === "customer" && (
            <table className="w-full text-xs">
              <thead><tr className="border-b text-muted-foreground"><th className="py-2 text-left">Kode</th><th className="py-2 text-left">Nama Customer</th><th className="py-2 text-left">Termin</th><th className="py-2 text-right">Saldo Piutang</th></tr></thead>
              <tbody>
                {customers.filter((c) => c.kode_customer.toLowerCase().includes(q) || c.nama_customer.toLowerCase().includes(q)).map((c) => (
                  <tr key={c.customer_id} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{c.kode_customer}</td>
                    <td className="py-1.5 font-medium">{c.nama_customer}</td>
                    <td className="py-1.5"><Badge variant="outline">{c.termin}</Badge></td>
                    <td className="py-1.5 text-right font-semibold">{formatRp(c.saldo_piutang)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          )}

          {tab === "item" && (
            <table className="w-full text-xs">
              <thead><tr className="border-b text-muted-foreground"><th className="py-2 text-left">SKU</th><th className="py-2 text-left">Nama Item</th><th className="py-2 text-left">Metode</th><th className="py-2 text-right">ROP</th><th className="py-2 text-right">HPP Std</th><th className="py-2 text-right">Harga Jual</th><th className="py-2 text-right">Stok</th><th className="py-2 text-right">Nilai Total</th></tr></thead>
              <tbody>
                {items.filter((i) => i.kode_sku.toLowerCase().includes(q) || i.nama_item.toLowerCase().includes(q)).map((i) => (
                  <tr key={i.sku_id} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{i.kode_sku}</td>
                    <td className="py-1.5 font-medium">{i.nama_item}</td>
                    <td className="py-1.5"><Badge variant="info">{i.metode_valuasi}</Badge></td>
                    <td className="py-1.5 text-right">{i.rop}</td>
                    <td className="py-1.5 text-right">{formatRp(i.hpp_standar)}</td>
                    <td className="py-1.5 text-right">{formatRp(i.harga_jual)}</td>
                    <td className={`py-1.5 text-right font-bold ${i.stok_total <= i.rop ? "text-rose-600" : ""}`}>{i.stok_total}</td>
                    <td className="py-1.5 text-right font-semibold">{formatRp(i.nilai_total)}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          )}

          {tab === "aset" && (
            <table className="w-full text-xs">
              <thead><tr className="border-b text-muted-foreground"><th className="py-2 text-left">Kode</th><th className="py-2 text-left">Nama Aset</th><th className="py-2 text-left">Tgl Perolehan</th><th className="py-2 text-left">Metode</th><th className="py-2 text-right">Harga Perolehan</th><th className="py-2 text-right">Akumulasi</th><th className="py-2 text-right">Status</th></tr></thead>
              <tbody>
                {aset.filter((a) => a.kode_aset.toLowerCase().includes(q) || a.nama_aset.toLowerCase().includes(q)).map((a) => (
                  <tr key={a.aset_id} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{a.kode_aset}</td>
                    <td className="py-1.5 font-medium">{a.nama_aset}</td>
                    <td className="py-1.5">{formatTgl(a.tgl_perolehan)}</td>
                    <td className="py-1.5">{a.metode_penyusutan}</td>
                    <td className="py-1.5 text-right">{formatRp(a.harga_perolehan)}</td>
                    <td className="py-1.5 text-right">{formatRp(a.akumulasi_tercatat)}</td>
                    <td className="py-1.5 text-right"><Badge variant={a.status_aset === "AKTIF" ? "success" : "danger"}>{a.status_aset}</Badge></td>
                  </tr>
                ))}
              </tbody>
            </table>
          )}

          {tab === "mapping" && (
            <table className="w-full text-xs">
              <thead><tr className="border-b text-muted-foreground"><th className="py-2 text-left">Kode Event</th><th className="py-2 text-left">Nama Event</th><th className="py-2 text-left">Akun Debit</th><th className="py-2 text-left">Akun Kredit</th><th className="py-2 text-left">Kondisi</th></tr></thead>
              <tbody>
                {mapping.filter((m) => m.kode_event.toLowerCase().includes(q) || m.nama_event.toLowerCase().includes(q)).map((m) => (
                  <tr key={m.map_id} className="border-b">
                    <td className="py-1.5 font-mono font-semibold">{m.kode_event}</td>
                    <td className="py-1.5 font-medium">{m.nama_event}</td>
                    <td className="py-1.5 font-mono text-emerald-700 dark:text-emerald-300">{m.akun_debit}</td>
                    <td className="py-1.5 font-mono text-blue-700 dark:text-blue-300">{m.akun_kredit}</td>
                    <td className="py-1.5 text-muted-foreground">{m.kondisi}</td>
                  </tr>
                ))}
              </tbody>
            </table>
          )}
        </CardContent>
      </Card>
    </div>
  )
}

