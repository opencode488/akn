import { clsx, type ClassValue } from "clsx"
import { twMerge } from "tailwind-merge"

export function cn(...inputs: ClassValue[]) {
  return twMerge(clsx(inputs))
}

export function formatRp(amount: number | string | null | undefined): string {
  const num = Number(amount ?? 0)
  if (!Number.isFinite(num)) return "Rp 0"
  const abs = Math.abs(Math.round(num))
  const formatted = abs.toLocaleString("id-ID")
  return num < 0 ? `(Rp ${formatted})` : `Rp ${formatted}`
}

const BULAN_ID = ["Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"]

export function formatTgl(iso: string | null | undefined): string {
  if (!iso) return "-"
  const clean = iso.slice(0, 10)
  const parts = clean.split("-")
  if (parts.length !== 3) return iso
  const [y, m, d] = parts
  const idx = parseInt(m, 10) - 1
  if (idx < 0 || idx > 11) return iso
  return `${d.padStart(2, "0")} ${BULAN_ID[idx]} ${y}`
}

export const ROLE_LABELS: Record<string, string> = {
  ROLE_PURCH: "Admin Pembelian",
  ROLE_SALES: "Admin Penjualan",
  ROLE_WH: "Kepala Gudang & Perajin",
  ROLE_CASHIER: "Kasir & Piutang",
  ROLE_ACC: "Bagian Akuntansi",
  ROLE_HR: "Admin HRD & Operasional",
}

