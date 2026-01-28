// Tombstone lifecycle tracking demo
#include <iostream>
#include <string>
#include <chrono>
#include <thread>
#include <vector>
#include "db/dbformat.h"

using namespace leveldb;

// Global tombstone lifecycle tracking
std::vector<TombstoneLifeCycle> g_tombstone_lifecycles;

// Statistics functions
void PrintTombstoneStatistics() {
    int active_count = 0;
    int deleted_count = 0;
    int64_t total_lifetime = 0;
    int64_t deleted_lifetime = 0;
    
    for (const auto& tc : g_tombstone_lifecycles) {
        if (tc.is_deleted) {
            deleted_count++;
            deleted_lifetime += tc.GetLifetimeMicros();
        } else {
            active_count++;
            total_lifetime += tc.GetLifetimeMicros();
        }
    }
    
    std::cout << "\n=== Tombstone Statistics ===" << std::endl;
    std::cout << "Active tombstones: " << active_count << std::endl;
    std::cout << "Deleted tombstones: " << deleted_count << std::endl;
    std::cout << "Total tombstones: " << g_tombstone_lifecycles.size() << std::endl;
    
    if (deleted_count > 0) {
        std::cout << "Average lifetime of deleted tombstones: " 
                  << (double)deleted_lifetime / deleted_count << " microseconds" << std::endl;
    }
    
    if (active_count > 0) {
        std::cout << "Average lifetime of active tombstones: " 
                  << (double)total_lifetime / active_count << " microseconds" << std::endl;
    }
}

int main() {
    std::cout << "=== Tombstone Lifecycle Tracking Demo ===" << std::endl;
    
    // Create some tombstones
    std::cout << "\n=== Creating tombstones ===" << std::endl;
    
    for (int i = 1; i <= 5; i++) {
        TombstoneLifeCycle tc;
        tc.key = "key" + std::to_string(i);
        tc.creation_time = std::chrono::high_resolution_clock::now();
        tc.is_deleted = false;
        
        g_tombstone_lifecycles.push_back(tc);
        std::cout << "Created tombstone for key: " << tc.key << std::endl;
        
        // Small delay between creations
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    
    // Show initial statistics
    PrintTombstoneStatistics();
    
    // Simulate some tombstones being deleted
    std::cout << "\n=== Simulating tombstone deletions ===" << std::endl;
    
    for (int i = 0; i < 3; i++) {
        if (i < g_tombstone_lifecycles.size() && !g_tombstone_lifecycles[i].is_deleted) {
            g_tombstone_lifecycles[i].deletion_time = std::chrono::high_resolution_clock::now();
            g_tombstone_lifecycles[i].is_deleted = true;
            
            int64_t lifetime = g_tombstone_lifecycles[i].GetLifetimeMicros();
            std::cout << "Deleted tombstone for key: " << g_tombstone_lifecycles[i].key 
                      << ", lifetime: " << lifetime << " microseconds" << std::endl;
        }
    }
    
    // Show final statistics
    PrintTombstoneStatistics();
    
    std::cout << "\n=== Demo completed ===" << std::endl;
    return 0;
}
