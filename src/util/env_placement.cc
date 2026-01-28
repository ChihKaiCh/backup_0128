#include "util/env_placement.h"

#include <sys/stat.h>
#include <stdlib.h>

namespace leveldb {

bool PlacementEnv::FileExistsOnFs(const std::string& path) {
  struct stat st;
  return ::stat(path.c_str(), &st) == 0;
}

PlacementEnv::PlacementEnv(Env* base,
                           const std::string& meta_dir,
                           const std::string& top_dir,
                           const std::string& bottom_dir)
  : EnvWrapper(base),
    meta_dir_(meta_dir),
    top_dir_(top_dir),
    bottom_dir_(bottom_dir),
    current_largest_level_(0) {}

std::string PlacementEnv::BaseName(const std::string& path) const {
  size_t pos = path.find_last_of('/');
  if (pos == std::string::npos) return path;
  return path.substr(pos + 1);
}

std::string PlacementEnv::RelPathFromKnownRoot(const std::string& fname) const {
  const std::string m = meta_dir_ + "/";
  const std::string t = top_dir_ + "/";
  const std::string b = bottom_dir_ + "/";

  if (fname.compare(0, m.size(), m) == 0) return fname.substr(m.size());
  if (fname.compare(0, t.size(), t) == 0) return fname.substr(t.size());
  if (fname.compare(0, b.size(), b) == 0) return fname.substr(b.size());

  // fallback：如果不是從我們三個 root 進來，就退回只用 basename
  return BaseName(fname);
}


bool PlacementEnv::IsSst(const std::string& base) const {
  return base.size() >= 4 && base.substr(base.size() - 4) == ".sst";
}

bool PlacementEnv::IsWalLog(const std::string& base) const {
  // WAL: 000123.log，注意 "LOG" 是 info log，不是 WAL
  if (base == "LOG") return false;
  return base.size() >= 4 && base.substr(base.size() - 4) == ".log";
}

bool PlacementEnv::IsInfoLog(const std::string& base) const {
  return base == "LOG";
}

bool PlacementEnv::IsManifestOrCurrentOrLock(const std::string& base) const {
  if (base == "CURRENT" || base == "LOCK") return true;
  if (base.find("MANIFEST-") == 0) return true;
  return false;
}

uint64_t PlacementEnv::ParseSstNumber(const std::string& base) const {
  // "000123.sst" -> 123
  if (!IsSst(base)) return 0;
  std::string num = base.substr(0, base.size() - 4);
  return static_cast<uint64_t>(strtoull(num.c_str(), nullptr, 10));
}

void PlacementEnv::HintSstLevel(uint64_t file_number, int level) {
  std::lock_guard<std::mutex> g(mu_);
  sst_level_hint_[file_number] = level;
}

void PlacementEnv::SetCurrentLargestLevel(int level) {
  std::lock_guard<std::mutex> g(mu_);
  current_largest_level_ = level;
}

std::string PlacementEnv::ChoosePathForCreate(const std::string& fname) {
  const std::string rel  = RelPathFromKnownRoot(fname);
  const std::string base = BaseName(fname);

  // metadata
  if (IsManifestOrCurrentOrLock(base)) return meta_dir_ + "/" + rel;
  // info log
  if (IsInfoLog(base)) return meta_dir_ + "/" + rel;
  // WAL 固定 bottom
  if (IsWalLog(base)) return bottom_dir_ + "/" + rel;

  // SST：依 level 決定 top/bottom
  if (IsSst(base)) {
    const uint64_t no = ParseSstNumber(base);

    int lvl = -1;
    int largest = 0;
    {
      std::lock_guard<std::mutex> g(mu_);
      largest = current_largest_level_;
      auto it = sst_level_hint_.find(no);
      if (it != sst_level_hint_.end()) lvl = it->second;
    }

    if (lvl == largest) {
      fprintf(stderr, "[PLACEMENT] SST %s no=%llu lvl=%d largest=%d -> BOTTOM\n",
              base.c_str(), (unsigned long long)no, lvl, largest);
      return bottom_dir_ + "/" + base;
    }
    fprintf(stderr, "[PLACEMENT] SST %s no=%llu lvl=%d largest=%d -> TOP\n",
            base.c_str(), (unsigned long long)no, lvl, largest);
    return top_dir_ + "/" + base;

  }

  // 其他：都先放 meta
    return meta_dir_ + "/" + rel;
}

std::string PlacementEnv::ChooseExistingPath(const std::string& fname) {
  const std::string rel  = RelPathFromKnownRoot(fname);

  std::string p = meta_dir_ + "/" + rel;
  if (FileExistsOnFs(p)) return p;

  p = top_dir_ + "/" + rel;
  if (FileExistsOnFs(p)) return p;

  p = bottom_dir_ + "/" + rel;
  if (FileExistsOnFs(p)) return p;

  // fallback：至少回 meta_dir_ + rel，別回 fname（避免跑去不存在的原路徑）
  return meta_dir_ + "/" + rel;
}

Status PlacementEnv::NewWritableFile(const std::string& fname, WritableFile** result) {
  std::string real = ChoosePathForCreate(fname);
  return target()->NewWritableFile(real, result);
}


Status PlacementEnv::NewConcurrentWritableFile(const std::string& fname, ConcurrentWritableFile** result) {
  std::string real = ChoosePathForCreate(fname);
  return target()->NewConcurrentWritableFile(real, result);
}

Status PlacementEnv::NewRandomAccessFile(const std::string& fname, RandomAccessFile** result) {
  std::string real = ChooseExistingPath(fname);
  return target()->NewRandomAccessFile(real, result);
}

Status PlacementEnv::NewSequentialFile(const std::string& fname, SequentialFile** result) {
  std::string real = ChooseExistingPath(fname);
  return target()->NewSequentialFile(real, result);
}

Status PlacementEnv::DeleteFile(const std::string& fname) {
  std::string real = ChooseExistingPath(fname);
  return target()->DeleteFile(real);
}

Status PlacementEnv::GetFileSize(const std::string& fname, uint64_t* file_size) {
  std::string real = ChooseExistingPath(fname);
  return target()->GetFileSize(real, file_size);
}

Status PlacementEnv::RenameFile(const std::string& src, const std::string& target_fname) {
  std::string real_src = ChooseExistingPath(src);
  std::string real_dst = ChoosePathForCreate(target_fname);
  return target()->RenameFile(real_src, real_dst);
}

bool PlacementEnv::FileExists(const std::string& fname) {
  std::string real = ChooseExistingPath(fname);
  return target()->FileExists(real);
}

Status PlacementEnv::CopyFile(const std::string& src, const std::string& dst) {
  std::string real_src = ChooseExistingPath(src);
  std::string real_dst = ChoosePathForCreate(dst);
  return target()->CopyFile(real_src, real_dst);
}

Status PlacementEnv::LinkFile(const std::string& src, const std::string& dst) {
  std::string real_src = ChooseExistingPath(src);
  std::string real_dst = ChoosePathForCreate(dst);
  return target()->LinkFile(real_src, real_dst);
}



Status PlacementEnv::GetChildren(const std::string& /*dir*/, std::vector<std::string>* result) {
  std::set<std::string> names;
  std::vector<std::string> tmp;

  tmp.clear();
  Status s1 = target()->GetChildren(meta_dir_, &tmp);
  if (s1.ok()) for (size_t i = 0; i < tmp.size(); i++) names.insert(tmp[i]);

  tmp.clear();
  Status s2 = target()->GetChildren(top_dir_, &tmp);
  if (s2.ok()) for (size_t i = 0; i < tmp.size(); i++) names.insert(tmp[i]);

  tmp.clear();
  Status s3 = target()->GetChildren(bottom_dir_, &tmp);
  if (s3.ok()) for (size_t i = 0; i < tmp.size(); i++) names.insert(tmp[i]);

  result->assign(names.begin(), names.end());
  return Status::OK();
}

}  // namespace leveldb
