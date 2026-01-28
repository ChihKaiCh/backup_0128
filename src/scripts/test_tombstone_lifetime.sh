#!/bin/bash

ulimit -n 65536
DBF="/tmp/tombstone_lifetime_test"

echo "清除舊資料庫..."
rm -rf "$DBF"

echo "=== 步驟 1: 插入 100,000 筆 ==="
./src/db_bench --db="$DBF" --benchmarks=fillrandom \
  --num=100000 --value_size=1024 --threads=1

echo -e "\n=== 步驟 2: 刪除 50,000 筆 (50%) ==="
./src/db_bench --db="$DBF" --benchmarks=deleterandom \
  --num=50000 --use_existing_db=1 --threads=1

echo -e "\n=== 步驟 3: 等待 5 秒 ==="
sleep 5

echo -e "\n=== 步驟 4: 執行 Compaction ==="
./src/db_bench --db="$DBF" --benchmarks=compactonce \
  --use_existing_db=1

echo -e "\n=== 完成 ==="