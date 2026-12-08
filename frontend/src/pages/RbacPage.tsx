import { useAuth } from "@/context/AuthContext"
import { Badge, Card, CardContent, CardHeader, CardTitle } from "@/components/ui"
import { ShieldCheck, Info } from "lucide-react"

const MATRIX = [
  { role: "ROLE_PURCH", nama: "Admin Pembelian (Rina)", uc1: "Create / Read", uc2: "–", uc3: "Read", uc4: "Read (ROP)", uc5: "–" },
  { role: "ROLE_SALES", nama: "Admin Penjualan (Budi)", uc1: "–", uc2: "Create / Read (SO, Kredit)", uc3: "Read", uc4: "Create (SPK)", uc5: "–" },
  { role: "ROLE_WH", nama: "Kepala Gudang & Perajin (Sari)", uc1: "Approve LPB", uc2: "Approve Surat Jalan", uc3: "–", uc4: "Create / Update", uc5: "–" },
  { role: "ROLE_CASHIER", nama: "Kasir & Piutang (Andi)", uc1: "Execute BKK", uc2: "Create Cash Sales", uc3: "Create BKM", uc4: "–", uc5: "–" },
  { role: "ROLE_ACC", nama: "Bagian Akuntansi (Dina)", uc1: "Audit / Read", uc2: "Audit / Read", uc3: "Approve Hapus Piutang", uc4: "Approve Opname", uc5: "Full Access (AJP, Closing, Laporan)" },
  { role: "ROLE_HR", nama: "Admin HRD & Operasional (Dewi)", uc1: "–", uc2: "–", uc3: "–", uc4: "–", uc5: "Input Jam Kerja/Presensi & Hitung Payroll" },
]

export function RbacPage() {
  const { user } = useAuth()
  return (
    <div className="space-y-5">
      <div>
        <h1 className="text-xl sm:text-2xl font-bold tracking-tight">Use Case &amp; Matriks Hak Akses (RBAC)</h1>
        <p className="text-sm text-muted-foreground">
          Pengendalian internal berbasis pemisahan tugas (Segregation of Duties) — 1 pengguna hanya memiliki 1 role
        </p>
      </div>

      <div className="rounded-xl border border-blue-300 bg-blue-50 dark:bg-blue-950/40 p-4 text-xs text-blue-900 dark:text-blue-200 flex gap-2.5">
        <Info className="h-4 w-4 shrink-0 mt-0.5" />
        <div>
          <strong>Catatan Pemisahan Tugas (Bab 6):</strong> Pada naskah drama lampiran PDF, tokoh Budi berperan sebagai Admin Penjualan sekaligus Kasir.
          Untuk menjaga integritas pengendalian internal, di aplikasi ini tugas tersebut dipisahkan menjadi dua akun terpisah:
          <strong> Budi (sales — ROLE_SALES)</strong> dan <strong>Andi (cashier — ROLE_CASHIER)</strong>. Selain itu ditambahkan role <strong>ROLE_HR (Dewi)</strong> sesuai Flowchart Gambar 4.
        </div>
      </div>

      <Card>
        <CardHeader>
          <CardTitle className="flex items-center gap-2">
            <ShieldCheck className="h-5 w-5 text-primary" /> Matriks Otoritas 6 Role × 5 Use Case
          </CardTitle>
        </CardHeader>
        <CardContent className="overflow-x-auto">
          <table className="w-full text-xs">
            <thead>
              <tr className="border-b text-muted-foreground">
                <th className="py-2 text-left">Role</th>
                <th className="py-2 text-left">Pengguna Demo</th>
                <th className="py-2 text-left">UC-01 (Beli)</th>
                <th className="py-2 text-left">UC-02 (Jual)</th>
                <th className="py-2 text-left">UC-03 (Kas/AR)</th>
                <th className="py-2 text-left">UC-04 (Stok)</th>
                <th className="py-2 text-left">UC-05 (Laporan/Payroll)</th>
              </tr>
            </thead>
            <tbody>
              {MATRIX.map((m) => (
                <tr key={m.role} className={`border-b ${user?.role_code === m.role ? "bg-primary/5 font-medium" : ""}`}>
                  <td className="py-2.5 font-mono font-semibold">
                    {m.role} {user?.role_code === m.role && <Badge variant="success" className="ml-1">Aktif</Badge>}
                  </td>
                  <td className="py-2.5">{m.nama}</td>
                  <td className="py-2.5">{m.uc1}</td>
                  <td className="py-2.5">{m.uc2}</td>
                  <td className="py-2.5">{m.uc3}</td>
                  <td className="py-2.5">{m.uc4}</td>
                  <td className="py-2.5">{m.uc5}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </CardContent>
      </Card>
    </div>
  )
}

