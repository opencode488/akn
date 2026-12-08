import React, { createContext, useContext, useEffect, useState, useCallback } from "react"
import { apiFetch } from "@/lib/api"
import { ToastContainer, ToastItem } from "@/components/ui"

export interface AuthUser {
  user_id: number
  username: string
  full_name: string
  role_code: string
}

export interface PeriodeInfo {
  periode_id: number
  bulan_tahun: string
  tgl_mulai?: string
  tgl_selesai?: string
  status_periode: "OPEN" | "CLOSED"
}

interface AuthContextValue {
  user: AuthUser | null
  periode: PeriodeInfo | null
  loading: boolean
  dark: boolean
  toggleDark: () => void
  login: (username: string, password: string) => Promise<void>
  logout: () => Promise<void>
  refreshMe: () => Promise<void>
  toast: (type: "success" | "error", message: string) => void
}

const AuthContext = createContext<AuthContextValue | null>(null)

export function AuthProvider({ children }: { children: React.ReactNode }) {
  const [user, setUser] = useState<AuthUser | null>(null)
  const [periode, setPeriode] = useState<PeriodeInfo | null>(null)
  const [loading, setLoading] = useState(true)
  const [dark, setDark] = useState(() => localStorage.getItem("sb_dark") === "1")
  const [toasts, setToasts] = useState<ToastItem[]>([])

  useEffect(() => {
    const root = document.documentElement
    if (dark) {
      root.classList.add("dark")
      localStorage.setItem("sb_dark", "1")
    } else {
      root.classList.remove("dark")
      localStorage.setItem("sb_dark", "0")
    }
  }, [dark])

  const toast = useCallback((type: "success" | "error", message: string) => {
    const id = Date.now() + Math.random()
    setToasts((prev) => [...prev, { id, type, message }])
    setTimeout(() => {
      setToasts((prev) => prev.filter((t) => t.id !== id))
    }, 5000)
  }, [])

  const refreshMe = useCallback(async () => {
    try {
      const res = await apiFetch<any>("/api/auth/me")
      setUser(res.user)
      setPeriode(res.periode)
    } catch {
      setUser(null)
      setPeriode(null)
    } finally {
      setLoading(false)
    }
  }, [])

  useEffect(() => {
    refreshMe()
  }, [refreshMe])

  const login = async (username: string, password: string) => {
    const res = await apiFetch<any>("/api/auth/login", {
      method: "POST",
      body: JSON.stringify({ username, password }),
    })
    localStorage.setItem("sb_token", res.token)
    setUser(res.user)
    setPeriode(res.periode)
    toast("success", `Selamat datang, ${res.user.full_name}`)
  }

  const logout = async () => {
    try {
      await apiFetch("/api/auth/logout", { method: "POST" })
    } catch {
      // ignore
    }
    localStorage.removeItem("sb_token")
    setUser(null)
    setPeriode(null)
  }

  return (
    <AuthContext.Provider
      value={{
        user,
        periode,
        loading,
        dark,
        toggleDark: () => setDark((d) => !d),
        login,
        logout,
        refreshMe,
        toast,
      }}
    >
      {children}
      <ToastContainer
        toasts={toasts}
        onDismiss={(id) => setToasts((p) => p.filter((x) => x.id !== id))}
      />
    </AuthContext.Provider>
  )
}

export function useAuth() {
  const ctx = useContext(AuthContext)
  if (!ctx) throw new Error("useAuth must be used inside AuthProvider")
  return ctx
}

