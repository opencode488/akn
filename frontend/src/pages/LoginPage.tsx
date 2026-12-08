import React, { useState } from "react"
import { useAuth } from "@/context/AuthContext"
import { Eye, EyeOff } from "lucide-react"

export function LoginPage() {
  const { login, toast } = useAuth()
  const [username, setUsername] = useState("")
  const [password, setPassword] = useState("")
  const [showPassword, setShowPassword] = useState(false)
  const [busy, setBusy] = useState(false)

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault()
    if (!username.trim() || !password) return
    setBusy(true)
    try {
      await login(username.trim(), password)
    } catch (err: any) {
      toast("error", err?.message || "Gagal login")
    } finally {
      setBusy(false)
    }
  }

  return (
    <div className="relative min-h-screen overflow-hidden bg-gradient-to-br from-[#eef4ff] via-[#dbe9ff] to-[#b9d2ff] text-slate-900 flex flex-col">
      {/* Latar belakang gelombang halus */}
      <div className="pointer-events-none absolute inset-0 overflow-hidden">
        <div className="absolute -top-32 -left-24 h-[420px] w-[420px] rounded-full bg-white/70 blur-3xl" />
        <div className="absolute top-1/4 left-1/3 h-[380px] w-[520px] rounded-full bg-[#c7dcff]/70 blur-3xl" />
        <div className="absolute -bottom-32 right-0 h-[460px] w-[600px] rounded-full bg-[#7aa8ff]/35 blur-3xl" />
        <svg
          className="absolute inset-x-0 bottom-0 w-full h-[58%] text-white/45"
          viewBox="0 0 1440 500"
          preserveAspectRatio="none"
          aria-hidden="true"
        >
          <defs>
            <linearGradient id="waveGrad1" x1="0%" y1="0%" x2="100%" y2="100%">
              <stop offset="0%" stopColor="#ffffff" stopOpacity="0.65" />
              <stop offset="50%" stopColor="#dbeafe" stopOpacity="0.35" />
              <stop offset="100%" stopColor="#60a5fa" stopOpacity="0.25" />
            </linearGradient>
            <linearGradient id="waveGrad2" x1="0%" y1="100%" x2="100%" y2="0%">
              <stop offset="0%" stopColor="#93c5fd" stopOpacity="0.35" />
              <stop offset="60%" stopColor="#eff6ff" stopOpacity="0.55" />
              <stop offset="100%" stopColor="#3b82f6" stopOpacity="0.22" />
            </linearGradient>
          </defs>
          <path
            d="M0,260 C320,140 560,360 920,250 C1180,170 1320,210 1440,260 L1440,500 L0,500 Z"
            fill="url(#waveGrad1)"
          />
          <path
            d="M0,330 C280,240 620,420 980,310 C1220,235 1340,285 1440,320 L1440,500 L0,500 Z"
            fill="url(#waveGrad2)"
          />
        </svg>
      </div>

      {/* Logo pojok kiri atas */}
      <header className="relative z-10 px-6 py-5 sm:px-12 sm:py-7 flex items-center gap-2.5">
        <div className="h-8 w-8 rounded-lg bg-gradient-to-br from-[#3b82f6] to-[#1d4ed8] text-white flex items-center justify-center font-bold text-xs shadow-md shadow-blue-500/25">
          RT
        </div>
        <span className="text-base font-bold tracking-tight text-[#0f2557]">PT RUPA TAPAK</span>
      </header>

      {/* Konten utama */}
      <main className="relative z-10 flex-1 flex items-center justify-center px-6 pb-12 pt-4 sm:px-10">
        <div className="w-full max-w-5xl grid md:grid-cols-12 gap-10 lg:gap-14 items-center">
          {/* Kiri: Identitas & elemen dekoratif mengambang */}
          <div className="md:col-span-6 space-y-5">
            <div className="hidden sm:flex flex-col items-end gap-2 max-w-sm ml-auto pr-4">
              <div className="rounded-full bg-white/45 backdrop-blur-sm px-3.5 py-1 text-[11px] text-slate-500 shadow-sm opacity-65">
                SAK EMKM • Basis Akrual • Non-PKP
              </div>
              <div className="rounded-full bg-white/65 backdrop-blur-sm px-3.5 py-1.5 text-xs text-slate-600 shadow-sm opacity-85">
                Sistem Akuntansi &amp; Pelaporan Terintegrasi
              </div>
              <div className="rounded-full bg-white/85 backdrop-blur-sm px-4 py-1.5 text-xs font-medium text-slate-700 shadow-sm">
                Silakan masuk dengan akun Anda untuk melanjutkan.
              </div>
            </div>

            <div className="space-y-1.5">
              <p className="text-[11px] font-semibold tracking-[0.26em] uppercase text-[#5c72a3]">
                SISTEM INFORMASI AKUNTANSI
              </p>
              <h1 className="text-4xl sm:text-5xl font-extrabold tracking-tight bg-gradient-to-r from-[#0b1f4d] via-[#1d4ed8] to-[#3b82f6] bg-clip-text text-transparent leading-tight">
                PT RUPA TAPAK
              </h1>
              <p className="text-xs sm:text-sm tracking-wide text-[#526899] pt-1">
                Usaha Jual Sepatu, Sandal dan Peralatan Sekolah
              </p>
            </div>
          </div>

          {/* Kanan: Kartu Login */}
          <div className="md:col-span-6 flex justify-center md:justify-end">
            <div className="w-full max-w-[390px] rounded-2xl bg-white/95 backdrop-blur-md p-7 sm:p-8 shadow-[0_20px_60px_-15px_rgba(37,99,235,0.2)] border border-white">
              <h2 className="text-lg font-bold text-slate-900">Masuk ke Akun</h2>

              <div className="mt-4 mb-6 flex items-center gap-6 border-b border-slate-100">
                <span className="border-b-2 border-[#2563eb] pb-2 text-sm font-semibold text-[#1e3a8a]">
                  Login Pengguna
                </span>
              </div>

              <form onSubmit={handleSubmit} className="space-y-4">
                <div>
                  <input
                    type="text"
                    value={username}
                    onChange={(e) => setUsername(e.target.value)}
                    placeholder="Username"
                    autoComplete="username"
                    required
                    className="h-11 w-full rounded-lg bg-[#f4f6fa] px-3.5 text-sm text-slate-900 placeholder:text-slate-400 border border-transparent focus:border-blue-400 focus:bg-white focus:outline-none focus:ring-2 focus:ring-blue-500/20 transition"
                  />
                </div>

                <div className="relative">
                  <input
                    type={showPassword ? "text" : "password"}
                    value={password}
                    onChange={(e) => setPassword(e.target.value)}
                    placeholder="Password"
                    autoComplete="current-password"
                    required
                    className="h-11 w-full rounded-lg bg-[#f4f6fa] pl-3.5 pr-10 text-sm text-slate-900 placeholder:text-slate-400 border border-transparent focus:border-blue-400 focus:bg-white focus:outline-none focus:ring-2 focus:ring-blue-500/20 transition"
                  />
                  <button
                    type="button"
                    onClick={() => setShowPassword((v) => !v)}
                    className="absolute inset-y-0 right-0 flex items-center px-3 text-slate-400 hover:text-slate-600 transition"
                    aria-label={showPassword ? "Sembunyikan password" : "Tampilkan password"}
                  >
                    {showPassword ? <EyeOff className="h-4 w-4" /> : <Eye className="h-4 w-4" />}
                  </button>
                </div>

                <button
                  type="submit"
                  disabled={busy}
                  className="mt-2 h-11 w-full rounded-lg bg-gradient-to-r from-[#2c82ff] to-[#2456ff] hover:from-[#1f75f5] hover:to-[#1d4be8] text-white text-sm font-semibold shadow-md shadow-blue-500/25 transition disabled:opacity-60 cursor-pointer"
                >
                  {busy ? "Memverifikasi..." : "Masuk"}
                </button>
              </form>
            </div>
          </div>
        </div>
      </main>
    </div>
  )
}
