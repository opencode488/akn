import { BrowserRouter, Navigate, Route, Routes } from "react-router-dom"
import { AuthProvider, useAuth } from "@/context/AuthContext"
import { Layout } from "@/components/Layout"
import { LoginPage } from "@/pages/LoginPage"
import { DashboardPage } from "@/pages/DashboardPage"
import { PembelianPage } from "@/pages/PembelianPage"
import { PenjualanPage } from "@/pages/PenjualanPage"
import { PersediaanPage } from "@/pages/PersediaanPage"
import { PenggajianPage } from "@/pages/PenggajianPage"
import { PelaporanPage } from "@/pages/PelaporanPage"
import { MasterDataPage } from "@/pages/MasterDataPage"
import { PengaturanPage } from "@/pages/PengaturanPage"

function AppRoutes() {
  const { user, loading } = useAuth()
  if (loading) {
    return (
      <div className="min-h-screen flex items-center justify-center text-sm text-muted-foreground">
        Memuat Sistem Informasi Akuntansi PT RUPA TAPAK...
      </div>
    )
  }
  if (!user) {
    return <LoginPage />
  }
  return (
    <Layout>
      <Routes>
        <Route path="/" element={<DashboardPage />} />
        <Route path="/pembelian" element={<PembelianPage />} />
        <Route path="/penjualan" element={<PenjualanPage />} />
        <Route path="/persediaan" element={<PersediaanPage />} />
        <Route path="/penggajian" element={<PenggajianPage />} />
        <Route path="/pelaporan" element={<PelaporanPage />} />
        <Route path="/master" element={<MasterDataPage />} />
        <Route path="/pengaturan" element={<PengaturanPage />} />
        <Route path="*" element={<Navigate to="/" replace />} />
      </Routes>
    </Layout>
  )
}

export default function App() {
  return (
    <AuthProvider>
      <BrowserRouter>
        <AppRoutes />
      </BrowserRouter>
    </AuthProvider>
  )
}

