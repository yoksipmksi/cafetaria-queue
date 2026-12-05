'use strict';
// Halaman kelola menu (khusus komputer kasir): tambah, ubah, sembunyikan, hapus.

(function () {
  const $ = (id) => document.getElementById(id);
  let idHapus = null;

  function tampilkanGalat(pesan) {
    $('galat').textContent = pesan || '';
    $('galat').hidden = !pesan;
  }

  function bacaHarga(input) {
    const nilai = input.value.trim();
    if (!/^\d+$/.test(nilai)) return null;
    return parseInt(nilai, 10);
  }

  function baris(m) {
    const nama = h('input', { class: 'input', type: 'text', value: m.nama, maxlength: '60', 'aria-label': 'Nama menu' });
    const harga = h('input', { class: 'input', type: 'number', value: String(m.harga), min: '0',
                               max: '10000000', step: '500', inputmode: 'numeric', 'aria-label': 'Harga' });
    const tampil = h('input', { type: 'checkbox', checked: m.aktif });
    const simpan = h('button', { class: 'btn small primary', type: 'button' }, 'Simpan');

    simpan.addEventListener('click', async () => {
      const angka = bacaHarga(harga);
      if (angka === null) { tampilkanToast('Harga harus berupa angka bulat.'); return; }
      simpan.disabled = true;
      try {
        await api('/api/menu/' + m.id, { method: 'PUT', body: { nama: nama.value, harga: angka, aktif: tampil.checked } });
        tampilkanToast('Menu disimpan.');
        await muat();
      } catch (e) {
        tampilkanToast(e.message);
        simpan.disabled = false;
      }
    });

    const hapus = h('button', { class: 'btn small', type: 'button', onclick: () => {
      idHapus = m.id;
      $('dlg-hapus-teks').textContent = 'Menu "' + m.nama + '" akan dihapus dari daftar. Pesanan yang sudah dibuat tidak terpengaruh.';
      $('dlg-hapus').returnValue = '';
      $('dlg-hapus').showModal();
    } }, 'Hapus');

    return h('li', { class: 'menu-admin-row' + (m.aktif ? '' : ' nonaktif') },
      nama, harga,
      h('label', { class: 'cek' }, tampil, ' Tampil'),
      simpan, hapus);
  }

  async function muat() {
    try {
      const daftar = await api('/api/menu/semua');
      tampilkanGalat('');
      $('isi').hidden = false;
      $('daftar').replaceChildren(...daftar.map(baris));
      $('kosong').hidden = daftar.length > 0;
      $('judul-daftar').textContent = 'Daftar menu (' + daftar.length + ')';
    } catch (e) {
      $('isi').hidden = true;
      tampilkanGalat(e.status === 403
        ? 'Halaman ini hanya bisa dibuka dari komputer kasir.'
        : e.message);
    }
  }

  $('btn-tambah').addEventListener('click', async () => {
    const angka = bacaHarga($('harga-baru'));
    if (angka === null) { tampilkanToast('Isi harga dengan angka bulat, misalnya 15000.'); return; }
    try {
      await api('/api/menu', { method: 'POST', body: { nama: $('nama-baru').value, harga: angka } });
      $('nama-baru').value = '';
      $('harga-baru').value = '';
      $('nama-baru').focus();
      tampilkanToast('Menu ditambahkan.');
      await muat();
    } catch (e) {
      tampilkanToast(e.message);
    }
  });

  $('btn-contoh').addEventListener('click', async () => {
    try {
      await api('/api/menu/contoh', { method: 'POST' });
      await muat();
    } catch (e) {
      tampilkanToast(e.message);
    }
  });

  $('dlg-hapus').addEventListener('close', async () => {
    if ($('dlg-hapus').returnValue !== 'ya' || idHapus === null) return;
    try {
      await api('/api/menu/' + idHapus, { method: 'DELETE' });
      tampilkanToast('Menu dihapus.');
      await muat();
    } catch (e) {
      tampilkanToast(e.message);
    }
  });

  muat();
})();
