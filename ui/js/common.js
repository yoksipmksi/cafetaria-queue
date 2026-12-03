'use strict';
// Fungsi bantu yang dipakai semua halaman.

const rupiah = (n) => 'Rp' + Number(n).toLocaleString('id-ID');

// Membuat elemen DOM dengan aman: teks selalu lewat textContent,
// jadi nama pelanggan tidak bisa menyisipkan HTML.
function h(tag, props, ...anak) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(props || {})) {
    if (k === 'class') e.className = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else if (v !== false && v != null) e.setAttribute(k, v === true ? '' : v);
  }
  for (const a of anak.flat()) {
    if (a == null || a === false) continue;
    e.append(a.nodeType ? a : document.createTextNode(String(a)));
  }
  return e;
}

// Pemanggil API. Melempar Error dengan pesan dari server (field "error").
async function api(path, opsi = {}) {
  const init = { method: opsi.method || 'GET', headers: {} };
  if (opsi.body !== undefined) {
    init.body = JSON.stringify(opsi.body);
    init.headers['Content-Type'] = 'application/json';
  }
  let res;
  try {
    res = await fetch(path, init);
  } catch (_) {
    const err = new Error('Tidak bisa terhubung ke aplikasi kasir.');
    err.jaringan = true;
    throw err;
  }
  let data = null;
  try { data = await res.json(); } catch (_) { /* tanpa isi */ }
  if (!res.ok) {
    const err = new Error((data && data.error) || 'Permintaan gagal.');
    err.status = res.status;
    throw err;
  }
  return data;
}

const waktuJam = (s) => (s ? s.slice(11, 16) : '');          // "2026-12-03 12:05:01" -> "12:05"
const ringkasItem = (item) => item.map((i) => i.jumlah + '× ' + i.menu).join(', ');

// Ingat nomor pesanan terakhir di HP (opsional; boleh gagal).
const NOMOR_KEY = 'cafetaria.nomorTerakhir';
function simpanNomor(n) { try { localStorage.setItem(NOMOR_KEY, String(n)); } catch (_) {} }
function ambilNomor() { try { return localStorage.getItem(NOMOR_KEY); } catch (_) { return null; } }
