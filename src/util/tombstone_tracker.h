#ifndef STORAGE_LEVELDB_INCLUDE_TOMBSTONE_TRACKER_H_
#define STORAGE_LEVELDB_INCLUDE_TOMBSTONE_TRACKER_H_

#include <map>
#include <string>
#include "pebblesdb/slice.h"

namespace leveldb {

struct TombstoneInfo {
  uint64_t create_time_micros;
  std::string key;
  
  TombstoneInfo() : create_time_micros(0), key() {}
  TombstoneInfo(uint64_t create_time, const std::string& k)
      : create_time_micros(create_time), key(k) {}
};

class TombstoneTracker {
 public:
  TombstoneTracker();
  ~TombstoneTracker();
  
   // 改：接受 const char* 和長度，或者 Slice
  void RecordCreate(const char* key_data, size_t key_len, uint64_t time_micros);
  void RecordDelete(const char* key_data, size_t key_len, uint64_t time_micros);
  void PrintStatistics() const;
  
 private:
  std::map<std::string, TombstoneInfo> active_tombstones_;
  uint64_t total_created_;
  uint64_t total_deleted_;
  uint64_t total_lifetime_micros_;
};

TombstoneTracker* GetTombstoneTracker();

}  // namespace leveldb

#endif