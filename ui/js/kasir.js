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

  const menit = (s) => Math.max(0, Math.floor((Date.now() - new Date(s.replace(' ', 'T'))) / 60000));

  function baris(p, { berikutnya = false, label = null, redup = false, aksi = null, meta = null } = {}) {
    return h('li', { class: 'row' + (berikutnya ? ' next' : '') + (redup ? ' dim' : '') },
      h('span', { class: 'chip' }, p.nomor),
      h('div', {},
        h('div', { class: 'row-name' }, p.nama, berikutnya ? h('span', { class: 'tag' }, label || 'Giliran berikutnya') : null),
        h('div', { class: 'row-items' }, ringkasItem(p.item)),
        h('div', { class: 'row-meta' },
          h('span', { class: 'row-total' }, rupiah(p.total)),
          h('span', { class: 'row-time' }, meta || 'Masuk ' + waktuJam(p.waktu_masuk)),
          meta ? null : h('span', { class: menit(p.waktu_masuk) >= 10 ? 'late' : '' }, menit(p.waktu_masuk) < 1 ? 'baru' : menit(p.waktu_masuk) + ' mnt'))),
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

  function gambarToko(t) {
    const bar = $('toko-bar');
    const tombol = $('btn-toko');
    bar.classList.toggle('tutup', !t.buka);
    tombol.hidden = false;
    if (t.buka) {
      $('toko-teks').textContent = 'Toko buka sejak ' + waktuJam(t.sejak) +
        '. Nomor antrean berikutnya: ' + t.nomor_berikutnya + '.';
      tombol.textContent = 'Tutup toko';
      tombol.classList.remove('primary');
    } else {
      $('toko-teks').textContent = 'Toko tutup. Pelanggan belum bisa memesan. Saat dibuka, nomor antrean mulai dari 1.';
      tombol.textContent = 'Buka toko';
      tombol.classList.add('primary');
    }
  }

  async function muat() {
    try {
      const [a, r, t] = await Promise.all([api('/api/antrean'), api('/api/riwayat'), api('/api/toko')]);
      $('offline').hidden = true;
      const kunci = JSON.stringify([a, r, t, Math.floor(Date.now() / 60000)]);
      if (kunci === terakhir) return;
      terakhir = kunci;

      gambarToko(t);

      $('n-menunggu').textContent = a.menunggu.length;
      $('n-diproses').textContent = a.diproses.length;
      $('btn-proses').disabled = a.menunggu.length === 0;
      $('btn-proses').textContent = a.menunggu.length ? 'Proses #' + a.menunggu[0].nomor : 'Proses berikutnya';
      $('st-menunggu').textContent = a.menunggu.length;
      $('st-diproses').textContent = a.diproses.length;
      $('st-selesai').textContent = r.length;
      $('st-tunggu').textContent = a.menunggu.length ? Math.max(...a.menunggu.map((x) => menit(x.waktu_masuk))) + ' mnt' : '–';

      isi($('list-menunggu'), a.menunggu, 'Belum ada pesanan yang menunggu.',
          (p, i) => baris(p, { berikutnya: i === 0 }));

      isi($('list-diproses'), a.diproses, 'Tidak ada pesanan yang sedang diproses.',
          // Urutan di sini = urutan diproses. Hanya yang pertama yang boleh diselesaikan lebih dulu.
          (p, i) => baris(p, {
            berikutnya: i === 0,
            label: 'Selesai berikutnya',
            meta: i === 0 ? null : 'Setelah #' + a.diproses[i - 1].nomor,
            aksi: h('button', { class: 'btn small' + (i === 0 ? ' primary' : ''), type: 'button',
                                disabled: i !== 0,
                                title: i === 0 ? null : 'Selesaikan #' + a.diproses[i - 1].nomor + ' dulu',
                                onclick: () => lakukan('/api/selesai/' + p.id, 'Pesanan #' + p.nomor + ' selesai.') }, 'Selesai')
          }));

      isi($('list-riwayat'), r, 'Belum ada pesanan yang selesai.',
          (p) => baris(p, { redup: true, meta: 'Selesai ' + waktuJam(p.waktu_selesai) }));
    } catch (_) {
      $('offline').hidden = false;
    }
  }

  $('btn-proses').addEventListener('click', () => lakukan('/api/proses'));

  $('btn-toko').addEventListener('click', () => {
    if ($('toko-bar').classList.contains('tutup')) {
      lakukan('/api/toko/buka');
    } else {
      $('dlg-toko').returnValue = '';
      $('dlg-toko').showModal();
    }
  });
  $('dlg-toko').addEventListener('close', () => {
    if ($('dlg-toko').returnValue === 'ya') lakukan('/api/toko/tutup');
  });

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

  // ---------- Pembaruan aplikasi ----------
  let infoUpdate = null;
  let timerUpdate = null;

  const mb = (n) => (n / 1048576).toFixed(1).replace('.', ',') + ' MB';

  function gambarUpdate(u) {
    infoUpdate = u;
    $('versi').textContent = 'v' + u.versi_sekarang;
    $('btn-cek-update').hidden = !u.aktif;

    const bar = $('update-bar');
    const teks = $('update-teks');
    const tombol = $('btn-pasang');
    const prog = $('update-progres');
    const progIsi = $('update-progres-isi');
    bar.classList.remove('gagal');
    tombol.hidden = true;
    prog.hidden = true;
    prog.classList.remove('tak-pasti');

    if (u.status === 'tersedia') {
      teks.textContent = 'Versi ' + u.versi_baru + ' tersedia' + (u.catatan ? ': ' + u.catatan : '.');
      tombol.textContent = 'Perbarui sekarang';
      tombol.hidden = !u.bisa_pasang;
    } else if (u.status === 'mengunduh') {
      let ket = 'Mengunduh versi ' + u.versi_baru + '… ';
      if (u.persen >= 0) {
        ket += u.persen + '% (' + mb(u.unduh_byte) + ' dari ' + mb(u.total_byte) + ')';
        progIsi.style.width = u.persen + '%';
        prog.setAttribute('aria-valuenow', String(u.persen));
      } else {                                   // ukuran total tidak diketahui
        ket += mb(u.unduh_byte);
        progIsi.style.width = '';
        prog.classList.add('tak-pasti');
        prog.removeAttribute('aria-valuenow');
      }
      teks.textContent = ket;
      prog.hidden = false;
    } else if (u.status === 'memverifikasi') {
      teks.textContent = 'Memeriksa keutuhan berkas unduhan…';
      progIsi.style.width = '100%';
      prog.setAttribute('aria-valuenow', '100');
      prog.hidden = false;
    } else if (u.status === 'memasang') {
      teks.textContent = u.pesan ||
        ('Memasang versi ' + u.versi_baru + '. Aplikasi akan tertutup dan terbuka lagi sendiri.');
    } else if (u.status === 'gagal_pasang') {
      bar.classList.add('gagal');
      teks.textContent = 'Pembaruan gagal: ' + u.pesan;
      tombol.textContent = 'Coba lagi';
      tombol.hidden = !u.bisa_pasang;
    } else {
      bar.hidden = true;
      return;
    }
    bar.hidden = false;
  }

  async function muatUpdate() {
    try {
      const u = await api('/api/update');
      gambarUpdate(u);
      return u;
    } catch (_) {
      return null;                               // diam: jangan ganggu kasir
    }
  }

  // Periksa status lebih sering saat unduhan berjalan agar persennya terasa mengalir.
  async function jadwalUpdate() {
    clearTimeout(timerUpdate);
    const u = await muatUpdate();
    const cepat = u && (u.status === 'mengunduh' || u.status === 'memverifikasi');
    timerUpdate = setTimeout(jadwalUpdate, cepat ? 600 : 3000);
  }

  $('btn-cek-update').addEventListener('click', async () => {
    try {
      await api('/api/update/cek', { method: 'POST' });
      toast('Memeriksa pembaruan…');
      for (let i = 0; i < 25; i++) {
        await new Promise((r) => setTimeout(r, 1000));
        const u = await api('/api/update');
        gambarUpdate(u);
        if (u.status === 'memeriksa') continue;
        if (u.status === 'tidak_ada') toast('Sudah memakai versi terbaru (v' + u.versi_sekarang + ').');
        else if (u.status === 'gagal_periksa') toast(u.pesan);
        return;
      }
    } catch (e) {
      toast(e.message);
    }
  });

  $('btn-pasang').addEventListener('click', () => {
    if (!infoUpdate) return;
    $('dlg-update-teks').textContent =
      'Versi ' + infoUpdate.versi_baru + ' akan diunduh, diperiksa keutuhannya, lalu dipasang.';
    $('dlg-update').returnValue = '';
    $('dlg-update').showModal();
  });

  $('dlg-update').addEventListener('close', async () => {
    if ($('dlg-update').returnValue !== 'ya') return;
    try {
      await api('/api/update/pasang', { method: 'POST' });
      await jadwalUpdate();
    } catch (e) {
      toast(e.message);
    }
  });

  muat();
  setInterval(muat, JEDA_MS);
  jadwalUpdate();
})();