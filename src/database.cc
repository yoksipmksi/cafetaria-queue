#include "database.h"

namespace cq {

namespace {
constexpr int kVersiSkema = 1;
}

Database::Database(const std::filesystem::path& file)
    : db_(file.u8string(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE) {
  db_.exec("PRAGMA journal_mode=WAL");
  db_.exec("PRAGMA foreign_keys=ON");
  migrasi();
  isiMenuContoh();
}

// Versi skema disimpan di PRAGMA user_version.
// Saat nanti butuh kolom/tabel baru: tambah blok "if (versi < 2)" di bawah.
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

  // if (versi < 2) { ... ALTER TABLE ... }

  db_.exec("PRAGMA user_version = " + std::to_string(kVersiSkema));
}

void Database::isiMenuContoh() {
  if (db_.execAndGet("SELECT COUNT(*) FROM menu").getInt() > 0) return;
  SQLite::Transaction tx(db_);
  SQLite::Statement q(db_, "INSERT INTO menu(nama, harga) VALUES (?, ?)");
  const std::pair<const char*, int> contoh[] = {
      {"Nasi Goreng", 15000}, {"Mie Ayam", 13000}, {"Ayam Geprek", 16000},
      {"Soto Ayam", 14000},   {"Es Teh", 4000},    {"Es Jeruk", 5000},
      {"Kopi Susu", 8000},    {"Air Mineral", 3000}};
  for (const auto& [nama, harga] : contoh) {
    q.bind(1, nama);
    q.bind(2, harga);
    q.exec();
    q.reset();
  }
  tx.commit();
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

int Database::simpanPesanan(const Pesanan& p) {
  SQLite::Transaction tx(db_);
  SQLite::Statement ins(db_,
      "INSERT INTO pesanan(nama_pelanggan, total, status) VALUES (?, ?, ?)");
  ins.bind(1, p.nama);
  ins.bind(2, p.total);
  ins.bind(3, toString(p.status));
  ins.exec();
  const int nomor = static_cast<int>(db_.getLastInsertRowid());

  SQLite::Statement item(db_,
      "INSERT INTO item_pesanan(nomor_pesanan, nama_menu, jumlah, harga_satuan) "
      "VALUES (?, ?, ?, ?)");
  for (const auto& i : p.item) {
    item.bind(1, nomor);
    item.bind(2, i.menu);
    item.bind(3, i.jumlah);
    item.bind(4, i.harga);
    item.exec();
    item.reset();
  }
  tx.commit();
  return nomor;
}

void Database::ubahStatus(int nomor, Status s) {
  SQLite::Statement q(db_,
      "UPDATE pesanan SET status = ?, "
      "waktu_selesai = CASE WHEN ? = 'selesai' THEN datetime('now','localtime') "
      "ELSE waktu_selesai END WHERE nomor = ?");
  const std::string st = toString(s);
  q.bind(1, st);
  q.bind(2, st);
  q.bind(3, nomor);
  q.exec();
}

Pesanan Database::bacaBaris(SQLite::Statement& q) {
  Pesanan p;
  p.nomor = q.getColumn(0).getInt();
  p.nama = q.getColumn(1).getString();
  p.total = q.getColumn(2).getInt();
  p.status = statusFromString(q.getColumn(3).getString());
  p.waktuMasuk = q.getColumn(4).getString();
  if (!q.getColumn(5).isNull()) p.waktuSelesai = q.getColumn(5).getString();
  p.item = muatItem(p.nomor);
  return p;
}

std::vector<ItemPesanan> Database::muatItem(int nomor) {
  std::vector<ItemPesanan> hasil;
  SQLite::Statement q(db_,
      "SELECT nama_menu, jumlah, harga_satuan FROM item_pesanan "
      "WHERE nomor_pesanan = ? ORDER BY id");
  q.bind(1, nomor);
  while (q.executeStep())
    hasil.push_back({q.getColumn(0).getString(), q.getColumn(1).getInt(),
                     q.getColumn(2).getInt()});
  return hasil;
}

static const char* kKolom =
    "SELECT nomor, nama_pelanggan, total, status, waktu_masuk, waktu_selesai "
    "FROM pesanan ";

std::optional<Pesanan> Database::cariPesanan(int nomor) {
  SQLite::Statement q(db_, std::string(kKolom) + "WHERE nomor = ?");
  q.bind(1, nomor);
  if (!q.executeStep()) return std::nullopt;
  return bacaBaris(q);
}

std::vector<Pesanan> Database::pesananAktif() {
  std::vector<Pesanan> hasil;
  SQLite::Statement q(db_, std::string(kKolom) +
      "WHERE status IN ('menunggu','diproses') ORDER BY nomor");
  while (q.executeStep()) hasil.push_back(bacaBaris(q));
  return hasil;
}

std::vector<Pesanan> Database::riwayat(int batas) {
  std::vector<Pesanan> hasil;
  SQLite::Statement q(db_, std::string(kKolom) +
      "WHERE status = 'selesai' ORDER BY waktu_selesai DESC, nomor DESC LIMIT ?");
  q.bind(1, batas);
  while (q.executeStep()) hasil.push_back(bacaBaris(q));
  return hasil;
}

}  // namespace cq
