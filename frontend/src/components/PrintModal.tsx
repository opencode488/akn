import React from "react"
import { Button, Card } from "@/components/ui"
import { Printer, X } from "lucide-react"

export function PrintModal({
  open,
  title,
  docNo,
  onClose,
  children,
}: {
  open: boolean
  title: string
  docNo?: string
  onClose: () => void
  children: React.ReactNode
}) {
  if (!open) return null
  return (
    <div className="fixed inset-0 z-50 flex items-center justify-center bg-black/60 p-4 overflow-y-auto print:static print:bg-white print:p-0">
      <Card className="w-full max-w-3xl bg-white text-slate-900 shadow-2xl print:shadow-none print:border-0 print:max-w-none">
        <div className="flex flex-wrap items-center justify-between gap-2 border-b px-4 sm:px-6 py-3 sm:py-4 no-print">
          <div>
            <h3 className="text-base font-bold">{title}</h3>
            {docNo && <p className="text-xs text-slate-500">Nomor Dokumen: {docNo}</p>}
          </div>
          <div className="flex gap-2">
            <Button size="sm" onClick={() => window.print()}>
              <Printer className="h-4 w-4" /> Cetak / Simpan PDF
            </Button>
            <Button size="sm" variant="outline" onClick={onClose}>
              <X className="h-4 w-4" /> Tutup
            </Button>
          </div>
        </div>
        <div className="p-4 sm:p-6 text-sm space-y-4">
          <div className="border-b pb-3 flex flex-col sm:flex-row sm:justify-between sm:items-start gap-2">
            <div>
              <h2 className="text-lg font-bold tracking-tight">PT RUPA TAPAK</h2>
              <p className="text-xs text-slate-600">
                Usaha Dagang Sepatu, Sandal, Peralatan Sekolah &amp; Jasa Reparasi/Bordir
              </p>
              <p className="text-xs text-slate-600">Jl. Merapi Raya No. 45, Surakarta • Non-PKP (SAK EMKM)</p>
            </div>
            <div className="text-right">
              <div className="text-sm font-bold uppercase text-blue-700">{title}</div>
              {docNo && <div className="text-xs font-mono font-semibold">{docNo}</div>}
            </div>
          </div>
          {children}
          <div className="pt-8 grid grid-cols-1 sm:grid-cols-3 gap-6 sm:gap-4 text-center text-xs text-slate-600">
            <div>
              <p className="mb-12">Dibuat Oleh,</p>
              <p className="border-t border-slate-400 pt-1 font-medium">Admin Operasional</p>
            </div>
            <div>
              <p className="mb-12">Diperiksa Oleh,</p>
              <p className="border-t border-slate-400 pt-1 font-medium">Kepala Gudang / Kasir</p>
            </div>
            <div>
              <p className="mb-12">Disetujui Oleh,</p>
              <p className="border-t border-slate-400 pt-1 font-medium">Bagian Akuntansi</p>
            </div>
          </div>
        </div>
      </Card>
    </div>
  )
}

