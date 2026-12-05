'use strict';
// Kerangka halaman: sidebar (bisa diciutkan jadi ikon), navbar, tombol kembali.
// Halaman kasir memakai kerangka penuh; halaman pelanggan hanya diberi logo.
(function () {
  const IK = {
    antrean: '<path d="M9 6h11M9 12h11M9 18h11M4 6h.01M4 12h.01M4 18h.01"/>',
    tambah: '<circle cx="12" cy="12" r="9"/><path d="M12 8v8M8 12h8"/>',
    menu: '<path d="M6 3v7a2 2 0 0 0 4 0V3M8 12v9M17 21V3c-2.5 1.5-3.5 4-3.5 7H17"/>',
    qr: '<rect x="3" y="3" width="7" height="7" rx="1"/><rect x="14" y="3" width="7" height="7" rx="1"/><rect x="3" y="14" width="7" height="7" rx="1"/><path d="M14 14h3v3M21 14v.01M14 21h3M21 17v4"/>',
    refresh: '<path d="M21 12a9 9 0 1 1-3-6.7L21 8M21 3v5h-5"/>',
    back: '<path d="M15 6l-6 6 6 6"/>',
    panel: '<rect x="3" y="4" width="18" height="16" rx="2"/><path d="M9 4v16"/>',
    ciut: '<path d="M11 6l-6 6 6 6M19 6l-6 6 6 6"/>',
  };
  const ikon = (n) => {
    const s = h('span', { class: 'ik', 'aria-hidden': 'true' });
    s.innerHTML = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round">' + IK[n] + '</svg>';
    return s;
  };
  const body = document.body;
  const q = new URLSearchParams(location.search);
  const mode = body.dataset.shell;
  const admin = mode === 'admin' || (mode === 'auto' && q.get('kasir') === '1');
  const logo = () => h('span', { class: 'logo' }, ikon('menu'));

  if (!admin) {
    const tb = document.querySelector('.topbar');
    if (tb) tb.prepend(logo());
    return;
  }

  const hal = body.dataset.page || 'tambah';
  const INFO = {
    antrean: ['Antrean pesanan', 'Pantau dan proses pesanan yang masuk'],
    tambah: ['Tambah pesanan', 'Catat pesanan pelanggan yang datang langsung'],
    menu: ['Kelola menu', 'Atur menu, harga, dan siapa yang bisa memesan apa'],
  }[hal];
  const kembaliKe = () => {
    if (history.length > 1 && document.referrer.startsWith(location.origin)) history.back();
    else location.href = 'kasir.html';
  };

  const item = (k, label, ik, href) => h('a', { class: 'nav-item' + (k === hal ? ' aktif' : ''), href, 'data-label': label,
    'aria-current': k === hal ? 'page' : null }, ikon(ik), h('span', { class: 'lbl' }, label));
  const aksi = (id, label, ik, tersembunyi) => h('button', { class: 'nav-item', id, type: 'button', 'data-label': label, hidden: !!tersembunyi },
    ikon(ik), h('span', { class: 'lbl' }, label));

  const side = h('aside', { class: 'side', id: 'side' },
    h('div', { class: 'brand' }, logo(), h('div', { class: 'lbl' }, h('strong', {}, 'Kafetaria'), h('small', {}, 'Kasir & antrean'))),
    h('nav', { class: 'nav', 'aria-label': 'Menu utama' },
      item('antrean', 'Antrean', 'antrean', 'kasir.html'),
      item('tambah', 'Tambah pesanan', 'tambah', 'pesan.html?kasir=1'),
      item('menu', 'Kelola menu', 'menu', 'menu.html'),
      hal === 'antrean' ? h('div', { class: 'nav-sep' }) : null,
      hal === 'antrean' ? aksi('btn-alamat', 'Alamat pelanggan', 'qr') : null,
      hal === 'antrean' ? aksi('btn-cek-update', 'Cek pembaruan', 'refresh', true) : null),
    h('div', { class: 'side-foot' },
      h('span', { class: 'versi lbl', id: 'versi' }),
      h('button', { class: 'nav-item desk-only', type: 'button', 'data-label': 'Ciutkan sidebar',
        onclick: () => toggle(true) }, ikon('ciut'), h('span', { class: 'lbl' }, 'Ciutkan'))));

  const pill = h('a', { class: 'pill', href: 'kasir.html', id: 'pill' }, h('i'), h('span', { id: 'pill-teks' }, 'Memuat…'));
  const jam = h('time', { class: 'jam', id: 'jam' });
  const navbar = h('header', { class: 'navbar' },
    h('button', { class: 'icon-btn', type: 'button', 'aria-label': 'Buka atau ciutkan sidebar', onclick: () => toggle(false) }, ikon('panel')),
    hal !== 'antrean' ? h('button', { class: 'icon-btn kembali-btn', type: 'button', 'aria-label': 'Kembali', onclick: kembaliKe },
      ikon('back'), h('span', {}, 'Kembali')) : null,
    h('div', { class: 'judul' }, h('h1', {}, INFO[0]), h('p', {}, INFO[1])),
    h('div', { class: 'kanan' }, pill, jam));

  const content = h('div', { class: 'content' });
  [...body.children].filter((e) => e.tagName !== 'SCRIPT' && e.tagName !== 'DIALOG' && !e.classList.contains('toast'))
    .forEach((e) => content.append(e));
  const backdrop = h('div', { class: 'backdrop', onclick: () => body.classList.remove('nav-buka') });
  body.classList.add('admin');
  body.prepend(side, backdrop, h('div', { class: 'app-main' }, navbar, content));

  const kecil = () => matchMedia('(max-width: 860px)').matches;
  try { if (localStorage.getItem('cafetaria.ciut') === '1') body.classList.add('ciut'); } catch (_) {}
  function toggle(hanyaCiut) {
    if (kecil()) { body.classList.toggle('nav-buka'); return; }
    const ciut = body.classList.toggle('ciut');
    try { localStorage.setItem('cafetaria.ciut', ciut ? '1' : '0'); } catch (_) {}
  }
  side.addEventListener('click', (e) => { if (kecil() && e.target.closest('a')) body.classList.remove('nav-buka'); });
  addEventListener('keydown', (e) => { if (e.key === 'Escape') body.classList.remove('nav-buka'); });

  const tik = () => {
    const d = new Date();
    jam.textContent = d.toLocaleDateString('id-ID', { weekday: 'short', day: 'numeric', month: 'short' }) + '  ' +
      d.toLocaleTimeString('id-ID', { hour: '2-digit', minute: '2-digit' }).replace('.', ':');
  };
  async function cekToko() {
    const teks = document.getElementById('pill-teks');
    try {
      const t = await api('/api/toko');
      pill.classList.toggle('tutup', !t.buka);
      teks.textContent = t.buka ? 'Toko buka · antrean berikutnya #' + t.nomor_berikutnya : 'Toko tutup';
    } catch (_) {
      pill.classList.add('tutup');
      teks.textContent = 'Terputus dari aplikasi';
    }
  }
  tik(); setInterval(tik, 20000);
  cekToko(); setInterval(cekToko, 4000);
})();
