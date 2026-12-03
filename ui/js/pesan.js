'use strict';
// Halaman pesan: dipakai pelanggan (dari HP) dan kasir (?kasir=1).

(function () {
  const $ = (id) => document.getElementById(id);
  const modeKasir = new URLSearchParams(location.search).get('kasir') === '1';
  const jumlah = new Map();     // id menu -> jumlah dipesan
  let menu = [];

  if (modeKasir) {
    $('judul').textContent = 'Tambah pesanan (kasir)';
    $('kembali').hidden = false;
  } else {
    const lalu = ambilNomor();
    if (/^\d+$/.test(lalu || '')) {
      $('link-lalu').textContent = 'nomor ' + lalu;
      $('link-lalu').href = 'status.html?nomor=' + lalu;
      $('pesanan-lalu').hidden = false;
    }
  }

  function tampilkanGalat(pesan) {
    $('galat').textContent = pesan || '';
    $('galat').hidden = !pesan;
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
      document.getElementById('kurang-' + m.id).disabled = n === 0;
      document.getElementById('tambah-' + m.id).disabled = n >= 20;
    }
    $('total').textContent = rupiah(total);
    $('ringkas').textContent = porsi ? porsi + ' porsi dipilih' : 'Pilih menu dulu';
    const butuhNama = $('nama').value.trim() === '';
    if (!porsi) $('ringkas').textContent = 'Pilih menu dulu';
    else if (butuhNama) $('ringkas').textContent = porsi + ' porsi · isi nama Anda';
    $('kirim').disabled = porsi === 0 || butuhNama;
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
          h('div', { class: 'menu-harga' }, rupiah(m.harga))),
        h('button', { type: 'button', class: 'add', onclick: () => ubah(m.id, 1) }, 'Tambah'),
        h('div', { class: 'stepper' },
          h('button', { type: 'button', id: 'kurang-' + m.id, 'aria-label': 'Kurangi ' + m.nama,
                        onclick: () => ubah(m.id, -1) }, '−'),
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
        simpanNomor(p.nomor);
        location.href = 'status.html?nomor=' + p.nomor;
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

  api('/api/menu')
    .then((data) => { menu = data; gambarMenu(); })
    .catch((e) => tampilkanGalat(e.message + ' Muat ulang halaman ini.'));
})();
