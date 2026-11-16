import { Link, Route, Routes, Navigate, useLocation } from "react-router-dom";
import type { ReactNode } from "react";
import { ContactListPage } from "./pages/ContactListPage";
import { ContactDetailPage } from "./pages/ContactDetailPage";
import { AboutPage } from "./pages/AboutPage";
import { AdminPage } from "./pages/AdminPage";

function NavLink({ to, children }: { to: string; children: ReactNode }) {
  const loc = useLocation();
  const active = loc.pathname === to || (to !== "/" && loc.pathname.startsWith(to));
  return (
    <Link
      to={to}
      className={
        active
          ? "rounded px-2 py-1 text-sm font-medium bg-ink text-white no-underline"
          : "rounded px-2 py-1 text-sm text-ink/80 hover:bg-white/60 no-underline"
      }
    >
      {children}
    </Link>
  );
}

export function App() {
  return (
    <div className="mx-auto max-w-5xl px-4 py-6">
      <header className="mb-6 flex flex-wrap items-baseline gap-3">
        <h1 className="m-0 text-xl font-semibold tracking-tight">Contact Demo</h1>
        <nav className="flex flex-wrap gap-1">
          <NavLink to="/admin">Admin</NavLink>
          <NavLink to="/contacts">Contacts</NavLink>
          <NavLink to="/about">About</NavLink>
        </nav>
      </header>
      <Routes>
        <Route path="/" element={<Navigate to="/admin" replace />} />
        <Route path="/admin" element={<AdminPage />} />
        <Route path="/contacts" element={<ContactListPage />} />
        <Route path="/contacts/:id" element={<ContactDetailPage />} />
        <Route path="/about" element={<AboutPage />} />
      </Routes>
    </div>
  );
}
