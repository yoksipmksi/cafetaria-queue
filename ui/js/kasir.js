'use strict';
// Halaman kasir: menampilkan antrean, memproses, dan menyelesaikan pesanan.

(function () {
  const $ = (id) => document.getElementById(id);
  const JEDA_MS = 2000;
  let terakhir = '';          // untuk melewati render ulang kalau data tidak berubah
  let toastTimer = null;

  function toast(pesan) {
    const t = $('toast');
    t.textContent = pesan;
    t.hidden = false;
    clearTimeout(toastTimer);
    toastTimer = setTimeout(() => { t.hidden = true; }, 3500);
  }

  function lama(s) {
    const m = Math.max(0, Math.floor((Date.now() - new Date(s.replace(' ', 'T'))) / 60000));
    return h('span', { class: m >= 10 ? 'late' : '' }, m < 1 ? 'baru' : m + ' mnt');
  }

  function baris(p, { berikutnya = false, redup = false, aksi = null, meta = null } = {}) {
    return h('li', { class: 'row' + (berikutnya ? ' next' : '') + (redup ? ' dim' : '') },
      h('span', { class: 'chip' }, p.nomor),
      h('div', {},
        h('div', { class: 'row-name' }, p.nama, berikutnya ? h('span', { class: 'tag' }, 'Giliran berikutnya') : null),
        h('div', { class: 'row-items' }, ringkasItem(p.item)),
        h('div', { class: 'row-meta' },
          h('span', { class: 'row-total' }, rupiah(p.total)),
          h('span', { class: 'row-time' }, meta || 'Masuk ' + waktuJam(p.waktu_masuk)),
          meta ? null : lama(p.waktu_masuk))),
      aksi);
  }

  function isi(ul, daftar, kosong, buat) {
    if (!daftar.length) {
      ul.replaceChildren(h('li', { class: 'empty' }, kosong));
      return;
    }
    ul.replaceChildren(...daftar.map(buat));
  }

  async function lakukan(path, ok) {
    try {
      await api(path, { method: 'POST' });
      if (ok) toast(ok);
    } catch (e) {
      toast(e.message);
    }
    terakhir = '';
    muat();
  }

  async function muat() {
    try {
      const [a, r] = await Promise.all([api('/api/antrean'), api('/api/riwayat')]);
      $('offline').hidden = true;
      const kunci = JSON.stringify([a, r, Math.floor(Date.now() / 60000)]);
      if (kunci === terakhir) return;
      terakhir = kunci;

      $('n-menunggu').textContent = a.menunggu.length;
      $('n-diproses').textContent = a.diproses.length;
      $('btn-proses').disabled = a.menunggu.length === 0;

      isi($('list-menunggu'), a.menunggu, 'Belum ada pesanan yang menunggu.',
          (p, i) => baris(p, { berikutnya: i === 0 }));

      isi($('list-diproses'), a.diproses, 'Tidak ada pesanan yang sedang diproses.',
          (p) => baris(p, {
            aksi: h('button', { class: 'btn small primary', type: 'button',
                                onclick: () => lakukan('/api/selesai/' + p.nomor, 'Pesanan #' + p.nomor + ' selesai.') }, 'Selesai')
          }));

      isi($('list-riwayat'), r, 'Belum ada pesanan yang selesai.',
          (p) => baris(p, { redup: true, meta: 'Selesai ' + waktuJam(p.waktu_selesai) }));
    } catch (_) {
      $('offline').hidden = false;
    }
  }

  $('btn-proses').addEventListener('click', () => lakukan('/api/proses'));

  $('btn-alamat').addEventListener('click', async () => {
    const kotak = $('alamat-isi');
    kotak.replaceChildren(h('p', {}, 'Memuat…'));
    $('dlg-alamat').showModal();
    try {
      const info = await api('/api/info');
      if (!info.alamat.length) {
        kotak.replaceChildren(h('p', {},
          'Komputer ini belum terhubung ke jaringan. Sambungkan ke Wi-Fi atau nyalakan hotspot, lalu buka lagi.'));
        return;
      }
      kotak.replaceChildren(...info.alamat.map((url) => {
        const qr = qrcode(0, 'M');
        qr.addData(url);
        qr.make();
        const gambar = h('div', { class: 'qr' });
        gambar.innerHTML = qr.createSvgTag({ cellSize: 5, margin: 2, scalable: true });   // hanya keluaran library QR
        return h('figure', { class: 'alamat' }, gambar, h('figcaption', {}, url));
      }));
      if (info.alamat.length > 1)
        kotak.append(h('p', {}, 'Ada lebih dari satu alamat. Pilih yang satu jaringan dengan HP pelanggan.'));
    } catch (e) {
      kotak.replaceChildren(h('p', {}, e.message));
    }
  });

  muat();
  setInterval(muat, JEDA_MS);
})();
