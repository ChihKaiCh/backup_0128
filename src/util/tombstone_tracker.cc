#include "tombstone_tracker.h"
#include <stdio.h>

namespace leveldb {

TombstoneTracker::TombstoneTracker()
    : active_tombstones_(),
      total_created_(0),
      total_deleted_(0),
      total_lifetime_micros_(0) {
  printf("[TombstoneTracker] Initialized\n");
}

TombstoneTracker::~TombstoneTracker() {
  PrintStatistics();
}

void TombstoneTracker::RecordCreate(const char* key_data, size_t key_len, uint64_t time_micros) {
  std::string key(key_data, key_len);
  
  if (active_tombstones_.find(key) != active_tombstones_.end()) {
    return;  // 跳過重複的鍵
  }
  
  active_tombstones_[key] = TombstoneInfo(time_micros, key);
  total_created_++;
  
  if (total_created_ <= 5 || total_created_ % 1000 == 0) {
    printf("[TombstoneTracker] Created: %llu, Active: %zu\n", 
           (unsigned long long)total_created_, active_tombstones_.size());
  }
}

void TombstoneTracker::RecordDelete(const char* key_data, size_t key_len, uint64_t time_micros) {
  // 強制輸出：證明這個函數有被調用
  static int call_count = 0;
  call_count++;
  if (call_count <= 10) {
    printf("[FORCE] RecordDelete called! count=%d, key_len=%zu\n", call_count, key_len);
  }
  
  std::string key(key_data, key_len);
  
  std::map<std::string, TombstoneInfo>::iterator it = active_tombstones_.find(key);
  if (it == active_tombstones_.end()) {
    // 強制輸出：找不到鍵
    if (call_count <= 10) {
      printf("[FORCE] Key NOT FOUND! active_tombstones.size=%zu\n", 
             active_tombstones_.size());
      
      // 印出前 3 個 active_tombstones 的鍵
      int count = 0;
      for (std::map<std::string, TombstoneInfo>::const_iterator iter = active_tombstones_.begin();
           iter != active_tombstones_.end() && count < 3; ++iter, ++count) {
        printf("[FORCE] Sample active key %d: len=%zu, first_bytes=", 
               count, iter->first.size());
        for (size_t i = 0; i < iter->first.size() && i < 8; i++) {
          printf("%02x ", (unsigned char)iter->first[i]);
        }
        printf("\n");
      }
    }
    return;
  }
  
  // 找到了！
  printf("[SUCCESS] Key FOUND! Tombstone matched!\n");
  
  uint64_t lifetime = time_micros - it->second.create_time_micros;
  total_lifetime_micros_ += lifetime;
  total_deleted_++;
  
  printf("[SUCCESS] total_deleted now = %llu, lifetime = %.3f sec\n",
         (unsigned long long)total_deleted_, lifetime / 1000000.0);
  
  active_tombstones_.erase(it);

  
  if (total_deleted_ <= 5 || total_deleted_ % 1000 == 0) {
    printf("[TombstoneTracker] Deleted: %llu, Active: %zu, Avg: %.3f sec\n", 
           (unsigned long long)total_deleted_, 
           active_tombstones_.size(),
           (total_lifetime_micros_ / total_deleted_) / 1000000.0);
  }
  
  if (active_tombstones_.empty() && total_deleted_ > 0) {
    printf("\n========== ALL TOMBSTONES CLEARED ==========\n");
    PrintStatistics();
    printf("============================================\n\n");
  }
}

void TombstoneTracker::PrintStatistics() const {
  printf("\n========== Tombstone Statistics ==========\n");
  printf("Total created:  %llu\n", (unsigned long long)total_created_);
  printf("Total deleted:  %llu\n", (unsigned long long)total_deleted_);
  printf("Still active:   %zu\n", active_tombstones_.size());
  
  if (total_deleted_ > 0) {
    uint64_t avg_lifetime = total_lifetime_micros_ / total_deleted_;
    printf("\n--- Lifetime Statistics ---\n");
    printf("Average lifetime: %llu microseconds (%.6f seconds)\n",
           (unsigned long long)avg_lifetime, avg_lifetime / 1000000.0);
    printf("Total time:       %llu microseconds (%.3f seconds)\n",
           (unsigned long long)total_lifetime_micros_, 
           total_lifetime_micros_ / 1000000.0);
  } else {
    printf("No tombstones deleted yet\n");
  }
  printf("==========================================\n");
}

static TombstoneTracker* global_tracker = NULL;

TombstoneTracker* GetTombstoneTracker() {
  if (global_tracker == NULL) {
    global_tracker = new TombstoneTracker();
  }
  return global_tracker;
}

}  // namespace leveldb