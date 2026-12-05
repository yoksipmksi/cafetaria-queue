'use strict';
// Halaman pesan: dipakai pelanggan (dari HP) dan kasir (?kasir=1).

(function () {
  const $ = (id) => document.getElementById(id);
  const modeKasir = new URLSearchParams(location.search).get('kasir') === '1';
  const jumlah = new Map();     // id menu -> jumlah dipesan
  let menu = [];
  let tokoBuka = false;

  if (modeKasir) {
    $('judul').textContent = 'Tambah pesanan (kasir)';
    $('kembali').hidden = false;
  } else {
    // Tampilkan tautan pesanan sebelumnya hanya jika masih berjalan.
    const lalu = ambilPesananTerakhir();
    if (lalu) {
      api('/api/pesanan/' + lalu.id).then((p) => {
        if (p.status === 'selesai') return;
        $('link-lalu').textContent = 'nomor ' + p.nomor;
        $('link-lalu').href = 'status.html?id=' + p.id;
        $('pesanan-lalu').hidden = false;
      }).catch(() => { /* abaikan */ });
    }
  }

  function tampilkanGalat(pesan) {
    $('galat').textContent = pesan || '';
    $('galat').hidden = !pesan;
  }

  function tampilkanInfo(teks, tautan) {
    const kotak = $('info');
    if (!teks) { kotak.replaceChildren(); return; }
    kotak.replaceChildren(h('p', { class: 'notice', role: 'status' }, teks, tautan || null));
  }

  function perbarui() {
    let total = 0, porsi = 0;
    for (const m of menu) {
      const n = jumlah.get(m.id) || 0;
      total += n * m.harga;
      porsi += n;
      const out = document.getElementById('qty-' + m.id);
      out.value = n;
      out.closest('li').classList.toggle('on', n > 0);
      document.getElementById('baru-' + m.id).disabled = !tokoBuka;
      document.getElementById('badge-' + m.id).textContent = n + '×';
      document.getElementById('sub-' + m.id).textContent = rupiah(n * m.harga);
      document.getElementById('kurang-' + m.id).disabled = n === 0;
      document.getElementById('tambah-' + m.id).disabled = !tokoBuka || n >= 20;
    }
    $('total').textContent = rupiah(total);
    const butuhNama = $('nama').value.trim() === '';
    $('ringkas').textContent = !tokoBuka ? 'Toko sedang tutup' : !porsi ? 'Pilih menu dulu'
      : butuhNama ? porsi + ' porsi · isi nama Anda' : porsi + ' porsi dipilih';
    $('kirim').disabled = !tokoBuka || porsi === 0 || $('nama').value.trim() === '';
  }

  function ubah(id, selisih) {
    const n = Math.max(0, Math.min(20, (jumlah.get(id) || 0) + selisih));
    jumlah.set(id, n);
    perbarui();
  }

  function gambarMenu() {
    $('menu').replaceChildren(...menu.map((m) =>
      h('li', {},
        h('div', {},
          h('div', { class: 'menu-nama' }, m.nama),
          h('div', { class: 'menu-harga' }, rupiah(m.harga)),
          h('div', { class: 'menu-sub', id: 'sub-' + m.id })),
        h('span', { class: 'qty-badge', id: 'badge-' + m.id, 'aria-hidden': 'true' }),
        h('button', { type: 'button', id: 'baru-' + m.id, class: 'add', onclick: () => ubah(m.id, 1) }, 'Tambah'),
        h('div', { class: 'stepper' },
          h('button', { type: 'button', id: 'kurang-' + m.id, 'aria-label': 'Kurangi ' + m.nama,
                        onclick: () => ubah(m.id, -1) }, '\u2212'),
          h('output', { id: 'qty-' + m.id, 'aria-live': 'polite' }, '0'),
          h('button', { type: 'button', id: 'tambah-' + m.id, 'aria-label': 'Tambah ' + m.nama,
                        onclick: () => ubah(m.id, 1) }, '+')))));
    perbarui();
  }

  async function kirim() {
    tampilkanGalat('');
    $('kirim').disabled = true;
    try {
      const item = menu
        .filter((m) => (jumlah.get(m.id) || 0) > 0)
        .map((m) => ({ menu_id: m.id, jumlah: jumlah.get(m.id) }));
      const p = await api('/api/pesanan', { method: 'POST', body: { nama: $('nama').value.trim(), item } });
      if (modeKasir) {
        location.href = 'kasir.html';
      } else {
        simpanPesananTerakhir(p);
        location.href = 'status.html?id=' + p.id;
      }
    } catch (e) {
      tampilkanGalat(e.message);
      perbarui();
    }
  }

  try { $('nama').value = localStorage.getItem('cafetaria.nama') || ''; } catch (_) {}
  $('nama').addEventListener('input', () => {
    try { localStorage.setItem('cafetaria.nama', $('nama').value.trim()); } catch (_) {}
    perbarui();
  });
  $('kirim').addEventListener('click', kirim);

  Promise.all([api('/api/toko'), api('/api/menu')])
    .then(([toko, daftar]) => {
      tokoBuka = toko.buka;
      menu = daftar;
      if (!toko.buka) {
        tampilkanInfo('Toko sedang tutup. Pesanan belum bisa diterima.');
      } else if (daftar.length === 0) {
        tampilkanInfo('Menu belum tersedia.',
          modeKasir ? h('span', {}, ' ', h('a', { href: 'menu.html' }, 'Kelola menu')) : null);
      }
      gambarMenu();
    })
    .catch((e) => tampilkanGalat(e.message + ' Muat ulang halaman ini.'));
})();