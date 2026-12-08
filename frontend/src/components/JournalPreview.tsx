import { formatRp } from "@/lib/utils"
import { Badge } from "@/components/ui"
import { CheckCircle2, AlertTriangle } from "lucide-react"

export interface PreviewLine {
  kode_akun: string
  nama_akun: string
  debit: number
  kredit: number
}

export function JournalPreview({
  title = "Pratinjau Jurnal Otomatis",
  lines,
}: {
  title?: string
  lines: PreviewLine[]
}) {
  const sumDr = lines.reduce((acc, l) => acc + (l.debit || 0), 0)
  const sumCr = lines.reduce((acc, l) => acc + (l.kredit || 0), 0)
  const balanced = sumDr > 0 && sumDr === sumCr

  return (
    <div className="rounded-xl border bg-muted/40 p-3.5 space-y-2.5">
      <div className="flex items-center justify-between">
        <span className="text-xs font-semibold uppercase tracking-wider text-muted-foreground">
          {title}
        </span>
        {balanced ? (
          <Badge variant="success" className="gap-1">
            <CheckCircle2 className="h-3.5 w-3.5" /> Seimbang ✔
          </Badge>
        ) : (
          <Badge variant="danger" className="gap-1">
            <AlertTriangle className="h-3.5 w-3.5" /> Tidak Seimbang
          </Badge>
        )}
      </div>
      <div className="overflow-x-auto">
        <table className="w-full text-xs">
          <thead>
            <tr className="border-b text-muted-foreground">
              <th className="py-1.5 text-left font-medium">Kode</th>
              <th className="py-1.5 text-left font-medium">Nama Akun</th>
              <th className="py-1.5 text-right font-medium">Debit</th>
              <th className="py-1.5 text-right font-medium">Kredit</th>
            </tr>
          </thead>
          <tbody>
            {lines.length === 0 ? (
              <tr>
                <td colSpan={4} className="py-3 text-center text-muted-foreground">
                  Lengkapi formulir untuk melihat pratinjau jurnal otomatis.
                </td>
              </tr>
            ) : (
              lines.map((l, idx) => (
                <tr key={idx} className="border-b last:border-0">
                  <td className="py-1.5 font-mono text-[11px]">{l.kode_akun}</td>
                  <td className="py-1.5">{l.nama_akun}</td>
                  <td className="py-1.5 text-right font-medium">
                    {l.debit > 0 ? formatRp(l.debit) : "-"}
                  </td>
                  <td className="py-1.5 text-right font-medium">
                    {l.kredit > 0 ? formatRp(l.kredit) : "-"}
                  </td>
                </tr>
              ))
            )}
          </tbody>
          {lines.length > 0 && (
            <tfoot>
              <tr className="border-t font-semibold bg-background/60">
                <td colSpan={2} className="py-1.5 text-right pr-3">Total</td>
                <td className="py-1.5 text-right">{formatRp(sumDr)}</td>
                <td className="py-1.5 text-right">{formatRp(sumCr)}</td>
              </tr>
            </tfoot>
          )}
        </table>
      </div>
    </div>
  )
}

