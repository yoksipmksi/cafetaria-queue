'use strict';
// Halaman status: memeriksa status pesanan ke server setiap 3 detik.

(function () {
  const $ = (id) => document.getElementById(id);
  const id = new URLSearchParams(location.search).get('id') || '';
  const JEDA_MS = 3000;
  let rincianTergambar = false;

  if (!/^\d+$/.test(id)) {
    $('keterangan').textContent = 'Alamat pesanan tidak valid. Buka halaman ini dari tautan setelah memesan.';
    return;
  }

  const LABEL = { menunggu: 'Menunggu', diproses: 'Sedang disiapkan', selesai: 'Selesai' };

  function keterangan(p) {
    if (p.status === 'diproses') return 'Pesanan Anda sedang disiapkan.';
    if (p.status === 'selesai') return 'Pesanan siap! Silakan ambil di konter.';
    if (p.didepan === 0) return 'Giliran Anda berikutnya.';
    return 'Ada ' + p.didepan + ' pesanan di depan Anda.';
  }

  function gambarRincian(p) {
    $('daftar').replaceChildren(...p.item.map((i) =>
      h('li', {}, h('span', {}, i.jumlah + '× ' + i.menu), h('span', {}, rupiah(i.jumlah * i.harga)))));
    $('total').textContent = rupiah(p.total);
    $('rincian').hidden = false;
    rincianTergambar = true;
  }

  async function periksa() {
    let lanjut = true;
    try {
      const p = await api('/api/pesanan/' + id);
      $('galat').hidden = true;
      $('nomor').textContent = p.nomor;
      $('badge').hidden = false;
      $('badge').className = 'badge ' + p.status;
      $('badge').textContent = LABEL[p.status];
      document.body.className = 's-' + p.status;
      const k = ['menunggu', 'diproses', 'selesai'].indexOf(p.status);
      document.querySelectorAll('#track li').forEach((li, i) => { li.className = i < k ? 'done' : i === k ? 'now' : ''; });
      $('keterangan').textContent = keterangan(p);
      document.title = '#' + p.nomor + ' ' + LABEL[p.status];
      if (!rincianTergambar) gambarRincian(p);
      if (p.status === 'selesai') lanjut = false;       // tidak perlu memeriksa lagi
    } catch (e) {
      if (e.status === 404) {
        $('keterangan').textContent = 'Pesanan tidak ditemukan. Pastikan alamat halaman ini benar.';
        lanjut = false;
      } else {
        $('galat').textContent = 'Belum tersambung ke kasir. Mencoba lagi…';
        $('galat').hidden = false;
      }
    }
    if (lanjut) setTimeout(periksa, JEDA_MS);
  }

  periksa();
})();
