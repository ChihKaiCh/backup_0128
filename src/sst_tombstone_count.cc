#include <dirent.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <iostream>

// 只包含必要的 pebblesdb 標頭檔（維持你原本可編譯的組合）
#include "pebblesdb/env.h"
#include "pebblesdb/table.h"
#include "pebblesdb/iterator.h"
#include "pebblesdb/slice.h"
#include "pebblesdb/options.h"

// 我們不依賴 db/dbformat.h，自己定義 internal key 解析（正確 little-endian）
struct ParsedInternalKey {
  leveldb::Slice user_key;
  uint64_t sequence;
  int type;  // 0=Deletion, 1=Value
};

static const int kTypeDeletion = 0;
static const int kTypeValue    = 1;

// 正確的小端（little-endian）解析：最低位在 [0]
static bool ParseInternalKey(const leveldb::Slice& internal_key, ParsedInternalKey* out) {
  const size_t n = internal_key.size();
  if (n < 8) return false;
  const unsigned char* p = reinterpret_cast<const unsigned char*>(internal_key.data() + n - 8);

  uint64_t num = 0;
  // 將最後 8 bytes 視為 little-endian 的 uint64: (sequence << 8) | type
  for (int i = 0; i < 8; ++i) {
    num |= (uint64_t)p[i] << (8 * i);
  }
  out->sequence = (num >> 8);
  out->type     = static_cast<int>(num & 0xff);
  out->user_key = leveldb::Slice(internal_key.data(), n - 8);
  return true;
}

using namespace leveldb;

static bool HasSuffix(const std::string& s, const std::string& suf) {
  return s.size() >= suf.size() && s.compare(s.size()-suf.size(), suf.size(), suf) == 0;
}

// 改名：同時抓 .sst 與 .ldb（最小修改）
static void ListTableFiles(const std::string& dir, std::vector<std::string>& out) {
  DIR* d = opendir(dir.c_str());
  if (!d) return;
  dirent* e;
  while ((e = readdir(d)) != nullptr) {
    if (strcmp(e->d_name, ".")==0 || strcmp(e->d_name, "..")==0) continue;
    std::string p = dir + "/" + e->d_name;
    struct stat st;
    if (stat(p.c_str(), &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      ListTableFiles(p, out);
    } else if (HasSuffix(p, ".sst") || HasSuffix(p, ".ldb")) {
      out.push_back(p);
    }
  }
  closedir(d);
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::cerr << "Usage: " << argv[0] << " <db_dir>\n";
    return 1;
  }

  std::string dbdir = argv[1];
  std::vector<std::string> tables;
  ListTableFiles(dbdir, tables);

  if (tables.empty()) {
    std::cerr << "No .sst/.ldb under " << dbdir << "\n";
    return 2;
  }

  Env* env = Env::Default();
  Options opt;                 // 沒動 comparator，維持你原本的做法
  uint64_t total_keys = 0, total_tomb = 0;

  for (size_t i = 0; i < tables.size(); ++i) {
    const std::string& path = tables[i];
    RandomAccessFile* file = nullptr;
    uint64_t size = 0;

    Status s1 = env->NewRandomAccessFile(path, &file);
    Status s2 = env->GetFileSize(path, &size);

    if (!s1.ok() || !s2.ok() || file == nullptr) {
      std::cerr << "skip: " << path << " open/size fail: "
                << s1.ToString() << " / " << s2.ToString() << "\n";
      delete file;
      continue;
    }

    Table* table = nullptr;
    // PebblesDB 的 Table::Open(…, Timer*)：沿用你原來的 5 參數簽名
    Status st = Table::Open(opt, file, size, &table, nullptr);

    if (!st.ok() || table == nullptr) {
      std::cerr << "skip: " << path << " open table fail: " << st.ToString() << "\n";
      delete file;
      continue;
    }

    uint64_t keys = 0, tomb = 0;
    ReadOptions ro;

    Iterator* it = table->NewIterator(ro);
    if (it != nullptr) {
      for (it->SeekToFirst(); it->Valid(); it->Next()) {
        ParsedInternalKey pik;
        if (ParseInternalKey(it->key(), &pik)) {
          ++keys;
          if (pik.type == kTypeDeletion) {
            ++tomb;
          }
        }
      }
      if (!it->status().ok()) {
        std::cerr << "warn: iterate " << path << " : "
                  << it->status().ToString() << "\n";
      }
      delete it;
    }

    delete table;
    delete file;

    double pct = keys ? (100.0 * tomb / keys) : 0.0;
    std::cout << path << " : keys=" << keys
              << " tomb=" << tomb << " (" << pct << "%)\n";

    total_keys += keys;
    total_tomb += tomb;
  }

  double tpct = total_keys ? (100.0 * total_tomb / total_keys) : 0.0;
  std::cout << "TOTAL : keys=" << total_keys
            << " tomb=" << total_tomb
            << " (" << tpct << "%) in " << tables.size() << " table files\n";

  return 0;
}
