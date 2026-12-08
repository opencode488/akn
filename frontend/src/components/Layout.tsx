import React, { useState } from "react"
import { NavLink } from "react-router-dom"
import { useAuth } from "@/context/AuthContext"
import { ROLE_LABELS, cn } from "@/lib/utils"
import { Badge, Button } from "@/components/ui"
import {
  LayoutDashboard,
  ShoppingCart,
  Store,
  Package,
  Users,
  FileBarChart2,
  Database,
  Settings,
  Sun,
  Moon,
  LogOut,
  Lock,
  Unlock,
  Menu,
  X,
} from "lucide-react"

const NAV_ITEMS = [
  { to: "/", label: "Dashboard", icon: LayoutDashboard, roles: ["ROLE_PURCH","ROLE_SALES","ROLE_WH","ROLE_CASHIER","ROLE_ACC","ROLE_HR"] },
  { to: "/pembelian", label: "Pembelian", icon: ShoppingCart, roles: ["ROLE_PURCH","ROLE_WH","ROLE_CASHIER","ROLE_ACC"] },
  { to: "/penjualan", label: "Penjualan", icon: Store, roles: ["ROLE_SALES","ROLE_WH","ROLE_CASHIER","ROLE_ACC","ROLE_PURCH"] },
  { to: "/persediaan", label: "Persediaan & Reparasi", icon: Package, roles: ["ROLE_WH","ROLE_SALES","ROLE_PURCH","ROLE_ACC"] },
  { to: "/penggajian", label: "Penggajian", icon: Users, roles: ["ROLE_HR","ROLE_CASHIER","ROLE_ACC"] },
  { to: "/pelaporan", label: "Pelaporan Keuangan", icon: FileBarChart2, roles: ["ROLE_ACC","ROLE_PURCH","ROLE_SALES","ROLE_WH","ROLE_CASHIER"] },
  { to: "/master", label: "Master Data", icon: Database, roles: ["ROLE_PURCH","ROLE_SALES","ROLE_WH","ROLE_CASHIER","ROLE_ACC","ROLE_HR"] },
  { to: "/pengaturan", label: "Pengaturan", icon: Settings, roles: ["ROLE_ACC","ROLE_PURCH","ROLE_SALES","ROLE_WH","ROLE_CASHIER","ROLE_HR"] },
]

export function Layout({ children }: { children: React.ReactNode }) {
  const { user, periode, dark, toggleDark, logout } = useAuth()
  const [mobileOpen, setMobileOpen] = useState(false)
  const role = user?.role_code || ""

  const navContent = (onNavigate?: () => void) => (
    <>
      <div className="p-4 border-b flex items-center justify-between gap-2">
        <div className="flex items-center gap-2.5 min-w-0">
          <div className="h-9 w-9 shrink-0 rounded-xl bg-primary text-primary-foreground flex items-center justify-center font-bold text-sm shadow-sm">
            RT
          </div>
          <div className="min-w-0">
            <div className="text-sm font-bold leading-tight truncate">PT RUPA TAPAK</div>
            <div className="text-[11px] text-muted-foreground leading-snug">
              Usaha Jual Sepatu, Sandal dan Peralatan Sekolah
            </div>
          </div>
        </div>
        {onNavigate && (
          <button
            type="button"
            onClick={onNavigate}
            className="lg:hidden rounded-lg p-1.5 text-muted-foreground hover:bg-accent"
            aria-label="Tutup menu"
          >
            <X className="h-5 w-5" />
          </button>
        )}
      </div>
      <nav className="flex-1 p-3 space-y-1 overflow-y-auto">
        {NAV_ITEMS.filter((n) => n.roles.includes(role)).map((item) => {
          const Icon = item.icon
          return (
            <NavLink
              key={item.to}
              to={item.to}
              end={item.to === "/"}
              onClick={onNavigate}
              className={({ isActive }) =>
                cn(
                  "flex items-center gap-2.5 rounded-lg px-3 py-2.5 text-sm font-medium transition-colors",
                  isActive
                    ? "bg-primary text-primary-foreground shadow-sm"
                    : "text-muted-foreground hover:bg-accent hover:text-accent-foreground"
                )
              }
            >
              <Icon className="h-4 w-4 shrink-0" />
              <span className="truncate">{item.label}</span>
            </NavLink>
          )
        })}
      </nav>
      <div className="p-3 border-t text-xs text-muted-foreground space-y-1 sm:hidden">
        <div className="font-medium text-foreground truncate">{user?.full_name}</div>
        <div className="text-[11px]">{user?.role_code}</div>
      </div>
    </>
  )

  return (
    <div className="min-h-screen flex bg-background text-foreground">
      {/* Sidebar Desktop */}
      <aside className="hidden lg:flex w-64 shrink-0 border-r bg-card flex-col no-print">
        {navContent()}
      </aside>

      {/* Mobile Drawer Sidebar */}
      {mobileOpen && (
        <div className="fixed inset-0 z-50 flex lg:hidden no-print">
          <div
            className="fixed inset-0 bg-black/50 backdrop-blur-xs"
            onClick={() => setMobileOpen(false)}
          />
          <aside className="relative z-10 w-72 max-w-[85vw] bg-card border-r flex flex-col shadow-2xl h-full">
            {navContent(() => setMobileOpen(false))}
          </aside>
        </div>
      )}

      {/* Main Content */}
      <div className="flex-1 flex flex-col min-w-0">
        <header className="min-h-14 border-b bg-card/80 backdrop-blur px-3 sm:px-6 py-2 flex items-center justify-between gap-2 sm:gap-4 no-print">
          <div className="flex items-center gap-2 min-w-0">
            <Button
              variant="outline"
              size="sm"
              className="lg:hidden px-2"
              onClick={() => setMobileOpen(true)}
              aria-label="Buka menu navigasi"
            >
              <Menu className="h-4 w-4" />
            </Button>
            <div className="flex items-center gap-1.5 sm:gap-2 min-w-0 flex-wrap">
              <span className="text-xs font-medium text-muted-foreground hidden md:inline">Periode Aktif:</span>
              <span className="text-xs sm:text-sm font-semibold truncate">{periode?.bulan_tahun || "01 Sep - 30 Nov 2026"}</span>
              <Badge variant={periode?.status_periode === "CLOSED" ? "danger" : "success"} className="gap-1 text-[10px] sm:text-xs px-2 py-0.5">
                {periode?.status_periode === "CLOSED" ? (
                  <Lock className="h-3 w-3" />
                ) : (
                  <Unlock className="h-3 w-3" />
                )}
                {periode?.status_periode || "OPEN"}
              </Badge>
            </div>
          </div>

          <div className="flex items-center gap-1.5 sm:gap-3 shrink-0">
            <div className="text-right hidden sm:block">
              <div className="text-sm font-semibold leading-none">{user?.full_name}</div>
              <div className="text-[11px] text-muted-foreground mt-0.5">
                {user?.role_code} • {ROLE_LABELS[user?.role_code || ""] || ""}
              </div>
            </div>
            <Badge variant="outline" className="sm:hidden text-[10px] font-mono">
              {user?.role_code?.replace("ROLE_", "")}
            </Badge>
            <Button variant="outline" size="sm" onClick={toggleDark} title="Mode Gelap/Terang" className="px-2 sm:px-3">
              {dark ? <Sun className="h-4 w-4" /> : <Moon className="h-4 w-4" />}
            </Button>
            <Button variant="ghost" size="sm" onClick={logout} title="Keluar" className="px-2 sm:px-3">
              <LogOut className="h-4 w-4" />
            </Button>
          </div>
        </header>

        <main className="flex-1 p-3 sm:p-6 overflow-y-auto min-w-0">
          {children}
        </main>
      </div>
    </div>
  )
}
