#include <iostream>
#include <string>
#include "pebblesdb/db.h"
#include "pebblesdb/options.h"

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "Usage: " << argv[0] << " /path/to/db" << std::endl;
    return 1;
  }
  std::string dbpath = argv[1];

  leveldb::Options options;
  options.create_if_missing = false;

  leveldb::DB* db = nullptr;
  leveldb::Status s = leveldb::DB::Open(options, dbpath, &db);
  if (!s.ok()) {
    std::cerr << "Open DB failed: " << s.ToString() << std::endl;
    return 2;
  }

  std::string stats;
  if (db->GetProperty("leveldb.tombstone-stats", &stats)) {
    std::cout << stats << std::endl;
  } else {
    std::cout << "tombstone-stats property not available" << std::endl;
  }

  // Optional: direct APIs if your DB interface includes them
  std::cout << "Average lifetime(us): " << db->GetAverageTombstoneLifetime() << std::endl;
  std::cout << "Active tombstones: " << db->GetActiveTombstoneCount() << std::endl;
  std::cout << "Deleted tombstones: " << db->GetDeletedTombstoneCount() << std::endl;

  delete db;
  return 0;
}
