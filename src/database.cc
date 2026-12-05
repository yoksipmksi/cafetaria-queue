#include "database.h"

namespace cq {

namespace {

constexpr int kVersiSkema = 2;

const char* kPilihPesanan =
    "SELECT id, no_antrean, sesi_id, nama_pelanggan, total, status, waktu_masuk, waktu_selesai "
    "FROM pesanan ";

}  // namespace

Database::Database(const std::filesystem::path& file)
    : db_(file.u8string(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE) {
  db_.exec("PRAGMA journal_mode=WAL");
  db_.exec("PRAGMA foreign_keys=ON");
  migrasi();
}

// Versi skema disimpan di PRAGMA user_version. Untuk perubahan struktur berikutnya,
// tambahkan blok "if (versi < 3)" dan naikkan kVersiSkema.
void Database::migrasi() {
  int versi = db_.execAndGet("PRAGMA user_version").getInt();

  if (versi < 1) {
    SQLite::Transaction tx(db_);
    db_.exec(R"sql(
      CREATE TABLE menu (
        id    INTEGER PRIMARY KEY AUTOINCREMENT,
        nama  TEXT    NOT NULL,
        harga INTEGER NOT NULL,
        aktif INTEGER NOT NULL DEFAULT 1
      );
      CREATE TABLE pesanan (
        nomor          INTEGER PRIMARY KEY AUTOINCREMENT,
        nama_pelanggan TEXT    NOT NULL,
        total          INTEGER NOT NULL,
        status         TEXT    NOT NULL DEFAULT 'menunggu',
        waktu_masuk    TEXT    NOT NULL DEFAULT (datetime('now','localtime')),
        waktu_selesai  TEXT
      );
      CREATE TABLE item_pesanan (
        id            INTEGER PRIMARY KEY AUTOINCREMENT,
        nomor_pesanan INTEGER NOT NULL REFERENCES pesanan(nomor),
        nama_menu     TEXT    NOT NULL,
        jumlah        INTEGER NOT NULL,
        harga_satuan  INTEGER NOT NULL
      );
      CREATE INDEX idx_pesanan_status ON pesanan(status);
      CREATE INDEX idx_item_nomor ON item_pesanan(nomor_pesanan);
    )sql");
    tx.commit();
  }

  if (versi < 2) {
    // Sesi toko: nomor antrean mulai dari 1 setiap toko dibuka.
    //  - pesanan.nomor (kunci) diganti nama menjadi id; nomor yang dilihat pelanggan
    //    kini kolom no_antrean (unik per sesi).
    //  - Data lama dipertahankan sebagai sesi 1.
    SQLite::Transaction tx(db_);
    db_.exec(R"sql(
      ALTER TABLE pesanan RENAME COLUMN nomor TO id;
      ALTER TABLE item_pesanan RENAME COLUMN nomor_pesanan TO pesanan_id;
      ALTER TABLE pesanan ADD COLUMN sesi_id INTEGER NOT NULL DEFAULT 1;
      ALTER TABLE pesanan ADD COLUMN no_antrean INTEGER NOT NULL DEFAULT 0;
      UPDATE pesanan SET no_antrean = id;
      CREATE UNIQUE INDEX idx_pesanan_sesi_no ON pesanan(sesi_id, no_antrean);
      CREATE TABLE sesi (
        id      INTEGER PRIMARY KEY AUTOINCREMENT,
        dibuka  TEXT NOT NULL DEFAULT (datetime('now','localtime')),
        ditutup TEXT
      );
      INSERT INTO sesi(id, dibuka, ditutup)
        SELECT 1, MIN(waktu_masuk),
               CASE WHEN SUM(status IN ('menunggu','diproses')) > 0
                    THEN NULL ELSE datetime('now','localtime') END
        FROM pesanan HAVING COUNT(*) > 0;
    )sql");
    tx.commit();
  }

  db_.exec("PRAGMA user_version = " + std::to_string(kVersiSkema));
}

// ====================== Menu ======================

int Database::isiMenuContoh() {
  SQLite::Transaction tx(db_);
  SQLite::Statement q(db_, "INSERT INTO menu(nama, harga) VALUES (?, ?)");
  const std::pair<const char*, int> contoh[] = {
      {"Nasi Goreng", 15000}, {"Mie Ayam", 13000}, {"Ayam Geprek", 16000},
      {"Soto Ayam", 14000},   {"Es Teh", 4000},    {"Es Jeruk", 5000},
      {"Kopi Susu", 8000},    {"Air Mineral", 3000}};
  int n = 0;
  for (const auto& [nama, harga] : contoh) {
    q.bind(1, nama);
    q.bind(2, harga);
    q.exec();
    q.reset();
    ++n;
  }
  tx.commit();
  return n;
}

std::vector<MenuItem> Database::semuaMenu(bool hanyaAktif) {
  std::vector<MenuItem> hasil;
  SQLite::Statement q(db_, hanyaAktif
      ? "SELECT id, nama, harga, aktif FROM menu WHERE aktif = 1 ORDER BY id"
      : "SELECT id, nama, harga, aktif FROM menu ORDER BY id");
  while (q.executeStep()) {
    hasil.push_back({q.getColumn(0).getInt(), q.getColumn(1).getString(),
                     q.getColumn(2).getInt(), q.getColumn(3).getInt() != 0});
  }
  return hasil;
}

std::optional<MenuItem> Database::cariMenu(int id) {
  SQLite::Statement q(db_, "SELECT id, nama, harga, aktif FROM menu WHERE id = ?");
  q.bind(1, id);
  if (!q.executeStep()) return std::nullopt;
  return MenuItem{q.getColumn(0).getInt(), q.getColumn(1).getString(),
                  q.getColumn(2).getInt(), q.getColumn(3).getInt() != 0};
}

int Database::jumlahMenu() {
  return db_.execAndGet("SELECT COUNT(*) FROM menu").getInt();
}

bool Database::namaMenuAda(const std::string& nama, int kecualiId) {
  SQLite::Statement q(db_, "SELECT 1 FROM menu WHERE nama = ? COLLATE NOCASE AND id != ? LIMIT 1");
  q.bind(1, nama);
  q.bind(2, kecualiId);
  return q.executeStep();
}

int Database::tambahMenu(const std::string& nama, int harga) {
  SQLite::Statement q(db_, "INSERT INTO menu(nama, harga) VALUES (?, ?)");
  q.bind(1, nama);
  q.bind(2, harga);
  q.exec();
  return static_cast<int>(db_.getLastInsertRowid());
}

bool Database::ubahMenu(int id, const std::string& nama, int harga, bool aktif) {
  SQLite::Statement q(db_, "UPDATE menu SET nama = ?, harga = ?, aktif = ? WHERE id = ?");
  q.bind(1, nama);
  q.bind(2, harga);
  q.bind(3, aktif ? 1 : 0);
  q.bind(4, id);
  return q.exec() > 0;
}

bool Database::hapusMenu(int id) {
  // Riwayat pesanan aman: item_pesanan menyimpan nama dan harga saat dipesan.
  SQLite::Statement q(db_, "DELETE FROM menu WHERE id = ?");
  q.bind(1, id);
  return q.exec() > 0;
}

// ====================== Sesi toko ======================

std::optional<Sesi> Database::sesiTerakhir() {
  SQLite::Statement q(db_, "SELECT id, dibuka, ditutup FROM sesi ORDER BY id DESC LIMIT 1");
  if (!q.executeStep()) return std::nullopt;
  Sesi s;
  s.id = q.getColumn(0).getInt();
  s.dibuka = q.getColumn(1).getString();
  if (!q.getColumn(2).isNull()) s.ditutup = q.getColumn(2).getString();
  return s;
}

int Database::bukaSesi() {
  db_.exec("INSERT INTO sesi DEFAULT VALUES");
  return static_cast<int>(db_.getLastInsertRowid());
}

void Database::tutupSesi(int id) {
  SQLite::Statement q(db_, "UPDATE sesi SET ditutup = datetime('now','localtime') WHERE id = ?");
  q.bind(1, id);
  q.exec();
}

int Database::nomorBerikutnya(int sesiId) {
  return db_.execAndGet("SELECT COALESCE(MAX(no_antrean), 0) + 1 FROM pesanan WHERE sesi_id = " +
                        std::to_string(sesiId)).getInt();
}

// ====================== Pesanan ======================

PesananBaru Database::simpanPesanan(const Pesanan& p, int sesiId) {
  SQLite::Transaction tx(db_);
  const int nomor = nomorBerikutnya(sesiId);

  SQLite::Statement ins(db_,
      "INSERT INTO pesanan(sesi_id, no_antrean, nama_pelanggan, total, status) "
      "VALUES (?, ?, ?, ?, ?)");
  ins.bind(1, sesiId);
  ins.bind(2, nomor);
  ins.bind(3, p.nama);
  ins.bind(4, p.total);
  ins.bind(5, toString(p.status));
  ins.exec();
  const int id = static_cast<int>(db_.getLastInsertRowid());

  SQLite::Statement item(db_,
      "INSERT INTO item_pesanan(pesanan_id, nama_menu, jumlah, harga_satuan) "
      "VALUES (?, ?, ?, ?)");
  for (const auto& i : p.item) {
    item.bind(1, id);
    item.bind(2, i.menu);
    item.bind(3, i.jumlah);
    item.bind(4, i.harga);
    item.exec();
    item.reset();
  }
  tx.commit();
  return {id, nomor};
}

void Database::ubahStatus(int id, Status s) {
  SQLite::Statement q(db_,
      "UPDATE pesanan SET status = ?, "
      "waktu_selesai = CASE WHEN ? = 'selesai' THEN datetime('now','localtime') "
      "ELSE waktu_selesai END WHERE id = ?");
  const std::string st = toString(s);
  q.bind(1, st);
  q.bind(2, st);
  q.bind(3, id);
  q.exec();
}

Pesanan Database::bacaBaris(SQLite::Statement& q) {
  Pesanan p;
  p.id = q.getColumn(0).getInt();
  p.nomor = q.getColumn(1).getInt();
  p.sesiId = q.getColumn(2).getInt();
  p.nama = q.getColumn(3).getString();
  p.total = q.getColumn(4).getInt();
  p.status = statusFromString(q.getColumn(5).getString());
  p.waktuMasuk = q.getColumn(6).getString();
  if (!q.getColumn(7).isNull()) p.waktuSelesai = q.getColumn(7).getString();
  p.item = muatItem(p.id);
  return p;
}

std::vector<ItemPesanan> Database::muatItem(int pesananId) {
  std::vector<ItemPesanan> hasil;
  SQLite::Statement q(db_,
      "SELECT nama_menu, jumlah, harga_satuan FROM item_pesanan "
      "WHERE pesanan_id = ? ORDER BY id");
  q.bind(1, pesananId);
  while (q.executeStep())
    hasil.push_back({q.getColumn(0).getString(), q.getColumn(1).getInt(),
                     q.getColumn(2).getInt()});
  return hasil;
}

std::optional<Pesanan> Database::cariPesanan(int id) {
  SQLite::Statement q(db_, std::string(kPilihPesanan) + "WHERE id = ?");
  q.bind(1, id);
  if (!q.executeStep()) return std::nullopt;
  return bacaBaris(q);
}

std::vector<Pesanan> Database::pesananAktif() {
  std::vector<Pesanan> hasil;
  SQLite::Statement q(db_, std::string(kPilihPesanan) +
      "WHERE status IN ('menunggu','diproses') ORDER BY id");
  while (q.executeStep()) hasil.push_back(bacaBaris(q));
  return hasil;
}

std::vector<Pesanan> Database::riwayat(int batas) {
  std::vector<Pesanan> hasil;
  SQLite::Statement q(db_, std::string(kPilihPesanan) +
      "WHERE status = 'selesai' AND sesi_id = (SELECT COALESCE(MAX(id), 0) FROM sesi) "
      "ORDER BY waktu_selesai DESC, id DESC LIMIT ?");
  q.bind(1, batas);
  while (q.executeStep()) hasil.push_back(bacaBaris(q));
  return hasil;
}

}  // namespace cq
