/*
Its is under the MIT license, to encourage reuse by cut-and-paste.

The original files are hosted here: https://github.com/sago007/PlatformFolders

Copyright (c) 2015 Poul Sander
Copyright (c) 2023 Your Name

Permission is hereby granted, free of charge, to any person
obtaining a copy of this software and associated documentation files
(the "Software"), to deal in the Software without restriction,
including without limitation the rights to use, copy, modify, merge,
publish, distribute, sublicense, and/or sell copies of the Software,
and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS
BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#ifndef SAGO_ACCESS_STATS_MANAGER_H
#define SAGO_ACCESS_STATS_MANAGER_H

#include <vector>
#include <string>
#include <map>
#include <memory>
#include <chrono>
#include <set>
#include <functional>

namespace sago {

/**
 * Operation type
 */
enum class OperationType {
    Read,
    Write,
    Create,
    Delete
};

/**
 * File type
 */
enum class FileType {
    Document,
    Image,
    Audio,
    Video,
    Archive,
    Executable,
    Other
};

/**
 * Access event
 */
struct AccessEvent {
    std::string folder_path;
    OperationType operation;
    FileType file_type;
    std::chrono::system_clock::time_point timestamp;
    std::string file_extension;
    size_t file_size;
};

/**
 * User behavior pattern
 */
struct BehaviorPattern {
    std::string folder_path;
    int hour_of_day;
    int day_of_week;
    OperationType dominant_operation;
    FileType dominant_file_type;
    uint64_t access_count;
    double confidence;
};

/**
 * Storage recommendation
 */
struct StorageRecommendation {
    std::string folder_path;
    double score;
    std::string reason;
    uint64_t access_frequency;
};

/**
 * Cache cleanup policy
 */
struct CacheCleanupPolicy {
    bool enabled = false;
    std::chrono::hours retention_period = std::chrono::hours(24 * 30); // 30 days
    size_t max_cache_size = 1024 * 1024 * 1024; // 1 GB
    bool delete_empty_folders = true;
    bool prioritize_large_files = false;
};

/**
 * Access statistics manager
 */
class AccessStatsManager {
public:
    AccessStatsManager();
    ~AccessStatsManager();
    
    /**
     * Record an access event
     */
    void RecordAccess(const AccessEvent& event);
    
    /**
     * Record an access event (convenience method)
     */
    void RecordAccess(const std::string& folder_path, OperationType operation, const std::string& file_path);
    
    /**
     * Analyze user behavior patterns
     */
    std::vector<BehaviorPattern> AnalyzeBehaviorPatterns() const;
    
    /**
     * Get recommended storage paths for a file type
     */
    std::vector<StorageRecommendation> GetRecommendedPaths(FileType file_type) const;
    
    /**
     * Get recommended storage paths for a file extension
     */
    std::vector<StorageRecommendation> GetRecommendedPaths(const std::string& file_extension) const;
    
    /**
     * Set cache cleanup policy
     */
    void SetCacheCleanupPolicy(const CacheCleanupPolicy& policy);
    
    /**
     * Get cache cleanup policy
     */
    CacheCleanupPolicy GetCacheCleanupPolicy() const;
    
    /**
     * Perform cache cleanup
     */
    size_t CleanupCache(const std::string& cache_folder) const;
    
    /**
     * Enable/disable data collection
     */
    void SetDataCollectionEnabled(bool enabled);
    
    /**
     * Check if data collection is enabled
     */
    bool IsDataCollectionEnabled() const;
    
    /**
     * Enable/disable data encryption
     */
    void SetDataEncryptionEnabled(bool enabled);
    
    /**
     * Check if data encryption is enabled
     */
    bool IsDataEncryptionEnabled() const;
    
    /**
     * Save statistics to file
     */
    bool SaveStatistics(const std::string& filename) const;
    
    /**
     * Load statistics from file
     */
    bool LoadStatistics(const std::string& filename);
    
    /**
     * Clear all statistics
     */
    void ClearStatistics();
    
    /**
     * Get file type from extension
     */
    static FileType GetFileTypeFromExtension(const std::string& extension);
    
    /**
     * Get file type from filename
     */
    static FileType GetFileTypeFromFilename(const std::string& filename);
    
private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace sago

#endif // SAGO_ACCESS_STATS_MANAGER_H