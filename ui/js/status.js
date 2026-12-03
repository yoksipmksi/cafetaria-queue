'use strict';
// Halaman status: memeriksa status pesanan ke server setiap 3 detik.

(function () {
  const $ = (id) => document.getElementById(id);
  const nomor = new URLSearchParams(location.search).get('nomor') || '';
  const JEDA_MS = 3000;
  let rincianTergambar = false;

  if (!/^\d+$/.test(nomor)) {
    $('keterangan').textContent = 'Nomor pesanan tidak valid. Buka halaman ini dari tautan setelah memesan.';
    return;
  }
  $('nomor').textContent = nomor;

  const LABEL = { menunggu: 'Menunggu', diproses: 'Sedang disiapkan', selesai: 'Selesai' };

  function keterangan(p) {
    if (p.status === 'diproses') return 'Pesanan Anda sedang disiapkan.';
    if (p.status === 'selesai') return 'Pesanan sudah selesai. Silakan ambil di konter.';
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
      const p = await api('/api/pesanan/' + nomor);
      $('galat').hidden = true;
      $('badge').hidden = false;
      $('badge').className = 'badge ' + p.status;
      $('badge').textContent = LABEL[p.status];
      $('keterangan').textContent = keterangan(p);
      document.title = '#' + nomor + ' ' + LABEL[p.status];
      if (!rincianTergambar) gambarRincian(p);
      if (p.status === 'selesai') lanjut = false;       // tidak perlu memeriksa lagi
    } catch (e) {
      if (e.status === 404) {
        $('keterangan').textContent = 'Nomor pesanan tidak ditemukan. Pastikan nomornya benar.';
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
