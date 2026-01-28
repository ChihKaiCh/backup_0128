#!/usr/bin/env python3
import subprocess
import re
import time
import os

def run_test():
    # db_path 是測試資料庫的存放位置（會自動創建）
    db_path = "/tmp/tombstone_test"
    
    # 設定 ulimit
    os.system("ulimit -n 65536")
    
    # 清除舊資料
    print("清除舊資料庫...")
    subprocess.run(["rm", "-rf", db_path])
    
    print("\n" + "="*60)
    print("=== 步驟 1: 插入 100,000 筆資料 ===")
    print("="*60)
    result1 = subprocess.run([
        "./db_bench",  # 改這裡：因為您在 src 目錄下
        f"--db={db_path}",
        "--benchmarks=fillrandom",
        "--num=100000",
        "--value_size=1024",
        "--threads=1",
        "--open_files=500"
    ], capture_output=True, text=True)
    
    print(result1.stdout)
    if result1.returncode != 0:
        print("錯誤:", result1.stderr)
        return False
    
    print("\n" + "="*60)
    print("=== 步驟 2: 刪除 50,000 筆資料（50%）===")
    print("="*60)
    result2 = subprocess.run([
        "./db_bench",
        f"--db={db_path}",
        "--benchmarks=deleterandom",
        "--num=50000",
        "--use_existing_db=1",
        "--threads=1",
        "--open_files=500"
    ], capture_output=True, text=True)
    
    print(result2.stdout)
    if result2.returncode != 0:
        print("錯誤:", result2.stderr)
        return False
    
    print("\n" + "="*60)
    print("=== 步驟 3: 等待 5 秒 ===")
    print("="*60)
    time.sleep(5)
    
    print("\n" + "="*60)
    print("=== 步驟 4: 執行 Compaction 清除 Tombstone ===")
    print("="*60)
    result3 = subprocess.run([
        "./db_bench",
        f"--db={db_path}",
        "--benchmarks=compactonce",
        "--use_existing_db=1",
        "--threads=1",
        "--open_files=500"
    ], capture_output=True, text=True)
    
    print(result3.stdout)
    if result3.returncode != 0:
        print("錯誤:", result3.stderr)
    
    # 解析所有輸出（包括 stdout 和 stderr）
    output = result1.stdout + result1.stderr + \
             result2.stdout + result2.stderr + \
             result3.stdout + result3.stderr
    
    print("\n" + "="*60)
    print("解析 Tombstone 統計資料:")
    print("="*60)
    
    # 提取統計資料
    created = re.search(r'Total created:\s+(\d+)', output)
    deleted = re.search(r'Total deleted:\s+(\d+)', output)
    active = re.search(r'Still active:\s+(\d+)', output)
    avg_lifetime = re.search(r'Avg lifetime:\s+(\d+)\s+microseconds\s+\(([\d.]+)\s+seconds\)', output)
    
    if created and deleted and active and avg_lifetime:
        print(f"✓ 創建的 tombstone:   {created.group(1)}")
        print(f"✓ 刪除的 tombstone:   {deleted.group(1)}")
        print(f"✓ 仍存活的 tombstone: {active.group(1)}")
        print(f"✓ 平均生命週期:      {avg_lifetime.group(2)} 秒 ({avg_lifetime.group(1)} 微秒)")
        
        # 驗證結果
        print("\n" + "="*60)
        print("驗證結果:")
        print("="*60)
        
        expected_created = 50000
        created_match = created.group(1) == str(expected_created)
        deleted_match = deleted.group(1) == str(expected_created)
        active_match = active.group(1) == "0"
        
        print(f"{'✅' if created_match else '❌'} 創建數量: {created.group(1)} (預期: {expected_created})")
        print(f"{'✅' if deleted_match else '❌'} 刪除數量: {deleted.group(1)} (預期: {expected_created})")
        print(f"{'✅' if active_match else '❌'} 全部清除: 剩餘 {active.group(1)} 個")
        
        if created_match and deleted_match and active_match:
            print("\n🎉 驗證通過！所有 tombstone 都已正確追蹤和清除！")
            return True
        else:
            print("\n⚠️  驗證失敗！數據不一致")
            return False
    else:
        print("❌ 無法解析統計資料")
        print("\n檢查點:")
        print("1. C++ 程式是否已正確修改？")
        print("2. 是否已重新編譯？(make clean && make db_bench)")
        print("3. 檢查輸出中是否有 'Tombstone Statistics'")
        print("\n完整輸出:")
        print("-" * 60)
        print(output[-2000:])  # 只顯示最後 2000 字元
        return False

if __name__ == "__main__":
    print("PebblesDB Tombstone 生命週期驗證腳本")
    print("="*60)
    
    # 檢查 db_bench 是否存在
    if not os.path.exists("./db_bench"):
        print("❌ 錯誤: 找不到 db_bench")
        print("請確認:")
        print("1. 您是否在 ~/pebblesdb/src 目錄下")
        print("2. 是否已編譯: make db_bench")
        exit(1)
    
    success = run_test()
    
    print("\n" + "="*60)
    if success:
        print("測試完成：成功 ✅")
    else:
        print("測試完成：失敗 ❌")
    print("="*60)
    
    exit(0 if success else 1)