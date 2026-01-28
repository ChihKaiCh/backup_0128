#ifndef PEBBLESDB_UTIL_ENV_PLACEMENT_H_
#define PEBBLESDB_UTIL_ENV_PLACEMENT_H_

#include <string>
#include <vector>
#include <set>
#include <unordered_map>
#include <mutex>
#include <stdint.h>

#include "include/pebblesdb/env.h"
#include "include/pebblesdb/status.h"

namespace leveldb {

class PlacementEnv : public EnvWrapper {
 public:
  PlacementEnv(Env* base,
               const std::string& meta_dir,
               const std::string& top_dir,
               const std::string& bottom_dir);

  virtual Status NewWritableFile(const std::string& fname, WritableFile** result);
  virtual Status NewConcurrentWritableFile(const std::string& fname, ConcurrentWritableFile** result);
  virtual Status NewRandomAccessFile(const std::string& fname, RandomAccessFile** result);
  virtual Status NewSequentialFile(const std::string& fname, SequentialFile** result);

  virtual Status DeleteFile(const std::string& fname);
  virtual Status GetFileSize(const std::string& fname, uint64_t* file_size);
  virtual Status RenameFile(const std::string& src, const std::string& target_fname);
  virtual bool FileExists(const std::string& fname);
  virtual Status CopyFile(const std::string& src, const std::string& target);
  virtual Status LinkFile(const std::string& src, const std::string& target);




  virtual Status GetChildren(const std::string& dir, std::vector<std::string>* result);

  // ===== hints for SST placement =====
  void HintSstLevel(uint64_t file_number, int level);
  void SetCurrentLargestLevel(int level);

 private:
  std::string BaseName(const std::string& path) const;
  std::string RelPathFromKnownRoot(const std::string& fname) const;
  bool IsSst(const std::string& base) const;
  bool IsWalLog(const std::string& base) const;        // 000123.log (WAL)
  bool IsInfoLog(const std::string& base) const;       // "LOG"
  bool IsManifestOrCurrentOrLock(const std::string& base) const;

  uint64_t ParseSstNumber(const std::string& base) const;

  std::string ChoosePathForCreate(const std::string& fname);
  std::string ChooseExistingPath(const std::string& fname);

  static bool FileExistsOnFs(const std::string& path);

 private:
  const std::string meta_dir_;
  const std::string top_dir_;
  const std::string bottom_dir_;

  std::mutex mu_;
  std::unordered_map<uint64_t, int> sst_level_hint_;  // file_number -> level
  int current_largest_level_;
};

}  // namespace leveldb

#endif
