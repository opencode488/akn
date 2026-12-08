import { useEffect, useRef, useState } from "react"
import mermaid from "mermaid"
import { Button, Card, CardContent, CardHeader, CardTitle } from "@/components/ui"

const FLOWCHARTS: { id: string; title: string; subtitle: string; code: string }[] = [
  {
    id: "g1",
    title: "Gambar 1 — Subsistem Pembelian",
    subtitle: "PO, PO Arrival (LPB), Purchase Return (MD), dan Pelunasan Utang (BKK)",
    code: `flowchart LR
      A["START"] --> B["Admin Pembelian: Input PO & Termin Vendor (2/10,n/30 | n/15 | n/30)"]
      B --> C["Kepala Gudang: PO Arrival / Input LPB & Cek Fisik"]
      C --> D{"Barang Sesuai & Tanpa Cacat?"}
      D -- Tidak --> E["Purchase Return (Memo Debit): Dr Utang / Cr Persediaan"]
      D -- Ya --> F["Verifikasi 3 Dokumen (PO + LPB + Faktur) -> Status: DITERIMA"]
      F --> G["Kasir: Pelunasan Sesuai Termin (Diskon 2% / Denda Kontrak)"]
      E --> H["Engine Server: Valuasi & Susun Ayat DR/CR"]
      G --> H
      H --> I{"Valid & DR == CR?"}
      I -- Tidak --> J["DB ROLLBACK & Log Error"]
      I -- Ya --> K["DB COMMIT: Update tb_pembelian, tb_stok, tb_jurnal_umum"]
      K --> L["Cetak Konfirmasi LPB, Memo Debit & BKK -> END"]`,
  },
  {
    id: "g2",
    title: "Gambar 2 — Subsistem Penjualan",
    subtitle: "Cash Sales, Sales Order (SO), SO Arrival (Surat Jalan), Sales Return (MK), dan Pelunasan (BKM)",
    code: `flowchart LR
      A["START"] --> B["Admin Penjualan / Kasir: Input SO & Termin Customer"]
      B --> C{"Jenis Bayar?"}
      C -- Kredit --> D["Kepala Gudang: SO Arrival & Surat Jalan (TERKIRIM)"]
      C -- Cash Sales --> E["Kasir: Penerimaan Tunai Seketika"]
      D --> F{"Ada Sales Return?"}
      F -- Ya --> G["Retur Penjualan (MK): Kurangi Piutang & Balik Stok"]
      F -- Tidak --> H["Kasir: Terima BKM (Cek Diskon 2% / Denda 1,5%)"]
      E --> I["Server: HPP (Selective/FIFO/MovAvg) & Aging"]
      G --> I
      H --> I
      I --> J{"Valid & DR == CR?"}
      J -- Ya --> K["DB COMMIT -> Cetak FJ, Surat Jalan, MK & BKM -> END"]
      J -- Tidak --> L["ROLLBACK & Log Error"]`,
  },
  {
    id: "g3",
    title: "Gambar 3 — Subsistem Persediaan & Reparasi",
    subtitle: "SPK Reparasi/Bordir, SPB Pemakaian Bahan, Stock Opname (OPN-) & Kontrol ROP",
    code: `flowchart LR
      A["START"] --> B["Perajin & Gudang: Input SPK Reparasi/Bordir & Hasil Fisik Opname"]
      B --> C["Konfirmasi Pemakaian Bahan (SPB) & Penyelesaian Jasa"]
      C --> D["Server Akuntansi: Bandingkan Qty Fisik vs Sistem"]
      D --> E{"Selisih Opname != 0 atau Ada Jasa?"}
      E -- Ya --> F["Susun Jurnal Penyesuaian, Cek DR == CR & Cek Qty <= ROP"]
      E -- Tidak --> G["Cetak Kartu Stok"]
      F --> H["DB COMMIT: Update tb_stok, tb_kartu_stok_detail, tb_jurnal_umum"]
      H --> I["Trigger Notifikasi ROP -> Buat Draft SPP ke Pembelian"]
      I --> J["Cetak Berita Acara OPN-, SPK Selesai & Kartu Stok -> END"]`,
  },
  {
    id: "g4",
    title: "Gambar 4 — Subsistem Pengupahan & Penggajian",
    subtitle: "Kartu Jam Kerja Perajin, Presensi Staf, Akrual Utang, Bayar Tunai & Pelunasan Utang Gaji",
    code: `flowchart LR
      A["START"] --> B["ROLE_HR: Input Kartu Jam Kerja Perajin & Presensi Staf"]
      B --> C["Hitung Beban Gaji & Upah (Akun Tunggal 6.1.1.01)"]
      C --> D{"Jenis Proses Payroll?"}
      D -- Akrual Utang --> E["Dr 6.1.1.01 / Cr 2.1.2.01 Utang Gaji"]
      D -- Tunai --> F["Dr 6.1.1.01 / Cr 1.1.1.01 Kas dan Bank"]
      D -- Pelunasan Utang --> G["Dr 2.1.2.01 / Cr 1.1.1.01 Kas dan Bank"]
      E --> H["Validasi DR == CR & DB COMMIT"]
      F --> H
      G --> H
      H --> I["Cetak Daftar Gaji, Slip Upah & BKK Gaji -> END"]`,
  },
  {
    id: "g5",
    title: "Gambar 5 — Subsistem Pelaporan Keuangan",
    subtitle: "AJP Akhir Periode, Cek Keseimbangan NSD, Jurnal Penutup, Lock Periode CLOSED & Laporan SAK EMKM",
    code: `flowchart TD
      A["START: Input Parameter Akhir Periode (Mesin 600j, SDA 1.000kg, Aging)"] --> B["1. Proses AJP & Posting Buku Besar"]
      B --> C["Susun Neraca Saldo Setelah Penyesuaian (NSD)"]
      C --> D{"2. NSD Seimbang SUM(DR) == SUM(CR)?"}
      D -- Tidak --> E["Koreksi Jurnal & Rekonsiliasi Bukti Memorial"]
      E --> B
      D -- Ya --> F["3. Eksekusi Jurnal Penutup (Nol-kan 4.x, 5.x, 6.x & Dividen -> Saldo Laba)"]
      F --> G["4. DB COMMIT & SET status_periode = CLOSED"]
      G --> H["5. Cetak Laba Rugi, Perubahan Ekuitas, Posisi Keuangan & CALK -> END"]`,
  },
  {
    id: "g6",
    title: "Gambar 6 — Diagram Use Case Aktor (RBAC)",
    subtitle: "6 Role Pengguna: PURCH, SALES, WH, CASHIER, ACC & HR",
    code: `flowchart LR
      P["ROLE_PURCH (Pembelian)"] --> UC1["UC-01: PO, LPB, Retur Beli & BKK"]
      W["ROLE_WH (Gudang & Perajin)"] --> UC1
      S["ROLE_SALES (Penjualan)"] --> UC2["UC-02: Cash Sales, SO, SJ & Retur Jual"]
      W --> UC2
      K["ROLE_CASHIER (Kasir & Piutang)"] --> UC2
      K --> UC3["UC-03: Pelunasan Piutang & BKM"]
      A["ROLE_ACC (Akuntansi)"] --> UC3
      W --> UC4["UC-04: SPK, Opname & ROP"]
      S --> UC4
      A --> UC4
      H["ROLE_HR (HRD & Operasional)"] --> UC5["UC-05: Payroll, AJP, Closing & Laporan SAK EMKM"]
      A --> UC5`,
  },
  {
    id: "g7",
    title: "Gambar 7 — Program Flowchart Modul Valuasi HPP",
    subtitle: "hitungHppPersediaan(sku_id, metode, qty_jual, tgl_trx) — Selective, FIFO Loop, Moving Average & Rollback",
    code: `flowchart TD
      A["START POST /so atau /tunai"] --> B{"Role Sesuai && Periode != CLOSED && Stok >= qty_jual?"}
      B -- Tidak --> C["Return HTTP 400 / 403"]
      B -- Ya --> D{"Metode Valuasi?"}
      D -- Selective --> E["hpp = qty_jual * harga(batch_seri)"]
      D -- Moving Avg --> F["hpp = qty_jual * (nilai / qty_total) — update tiap beli"]
      D -- FIFO --> G["Ambil Layer Terlama WHERE qty_sisa > 0 ORDER BY tgl ASC"]
      G --> H{"layer.qty_sisa >= sisa_jual?"}
      H -- Tidak --> I["Habiskan Layer & Ulangi WHILE sisa_jual > 0"]
      I --> H
      H -- Ya --> J["Potong Sisa Layer & Selesai"]
      E --> K["BEGIN DB TRANSACTION: Insert Jurnal & Update Layer"]
      F --> K
      J --> K
      K --> L{"SQL Sukses && DR == CR?"}
      L -- Tidak --> M["DB ROLLBACK & Log Error (HTTP 500)"]
      L -- Ya --> N["DB COMMIT & HTTP 201 (Cetak FJ + SJ)"]`,
  },
  {
    id: "g8",
    title: "Gambar 8 — Program Flowchart Modul Pelunasan Piutang",
    subtitle: "prosesPelunasanPiutang(faktur_id, tgl_bayar, nominal_bayar) — Diskon 2%, Denda 1,5%, Parsial & Rollback",
    code: `flowchart TD
      A["START POST /bkm"] --> B{"Role == CASHIER && Status != LUNAS && 0 < nominal <= sisa_ar?"}
      B -- Tidak --> C["Return HTTP 400 / 403 / 409"]
      B -- Ya --> D["selisih = DATEDIFF(tgl_bayar, tgl_fj)"]
      D --> E{"Termin 2/10 && selisih <= 10 && Lunas Penuh?"}
      E -- Ya --> F["Diskon 2% * sisa_ar; kas = sisa_ar - diskon; sisa_ar = 0"]
      E -- Tidak --> G{"tgl_bayar > tgl_jatuh_tempo?"}
      G -- Ya --> H["Denda 1,5% * nominal_bayar; kas = nominal + denda"]
      G -- Tidak --> I["Pelunasan Normal / Parsial: kas = nominal; sisa_ar -= nominal"]
      F --> J["BEGIN DB TRANSACTION: Insert Jurnal & Update Status"]
      H --> J
      I --> J
      J --> K{"SQL Sukses && DR == CR?"}
      K -- Tidak --> L["DB ROLLBACK & Log Error"]
      K -- Ya --> M["DB COMMIT & HTTP 201 (Cetak BKM)"]`,
  },
]

export function FlowchartPage() {
  const [selected, setSelected] = useState(FLOWCHARTS[0].id)
  const containerRef = useRef<HTMLDivElement>(null)
  const current = FLOWCHARTS.find((f) => f.id === selected) || FLOWCHARTS[0]

  useEffect(() => {
    mermaid.initialize({ startOnLoad: false, theme: "neutral", securityLevel: "loose" })
    const render = async () => {
      if (!containerRef.current) return
      try {
        const { svg } = await mermaid.render(`mermaid-${current.id}-${Date.now()}`, current.code)
        containerRef.current.innerHTML = svg
      } catch {
        containerRef.current.innerText = current.code
      }
    }
    render()
  }, [current])

  return (
    <div className="space-y-5">
      <div>
        <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Flowchart Sistem &amp; Algoritma (Gambar 1–8)</h1>
        <p className="text-sm text-muted-foreground">
          Diagram alur interaktif seluruh subsistem dan algoritma kritis dari laporan PT RUPA TAPAK
        </p>
      </div>

      <div className="flex flex-wrap gap-2">
        {FLOWCHARTS.map((f) => (
          <Button key={f.id} size="sm" variant={selected === f.id ? "default" : "outline"} onClick={() => setSelected(f.id)}>
            {f.title.split("—")[0].trim()}
          </Button>
        ))}
      </div>

      <Card>
        <CardHeader>
          <CardTitle>{current.title}</CardTitle>
          <p className="text-xs text-muted-foreground">{current.subtitle}</p>
        </CardHeader>
        <CardContent>
          <div ref={containerRef} className="overflow-x-auto rounded-xl border bg-white p-4 text-slate-900 flex justify-center" />
        </CardContent>
      </Card>
    </div>
  )
}

