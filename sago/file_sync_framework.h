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

#ifndef SAGO_FILE_SYNC_FRAMEWORK_H
#define SAGO_FILE_SYNC_FRAMEWORK_H

#include <vector>
#include <string>
#include <map>
#include <memory>
#include <functional>
#include <chrono>

namespace sago {

/**
 * Sync direction
 */
enum class SyncDirection {
    Upload,
    Download,
    Bidirectional
};

/**
 * Sync conflict resolution strategy
 */
enum class ConflictResolution {
    KeepLocal,
    KeepRemote,
    Merge,
    CreateCopy,
    AskUser
};

/**
 * Sync status
 */
enum class SyncStatus {
    Idle,
    Running,
    Paused,
    Completed,
    Failed,
    Cancelled
};

/**
 * File sync entry
 */
struct SyncFileEntry {
    std::string path;
    std::string hash;
    std::chrono::system_clock::time_point modified_time;
    size_t size;
    bool is_directory;
};

/**
 * Sync conflict
 */
struct SyncConflict {
    std::string local_path;
    std::string remote_path;
    SyncFileEntry local_file;
    SyncFileEntry remote_file;
    ConflictResolution resolution;
};

/**
 * Sync progress
 */
struct SyncProgress {
    std::string current_file;
    uint64_t total_files;
    uint64_t completed_files;
    uint64_t total_bytes;
    uint64_t transferred_bytes;
    double percentage;
    SyncStatus status;
    std::string message;
};

/**
 * Sync result
 */
struct SyncResult {
    SyncStatus status;
    uint64_t files_synced;
    uint64_t bytes_transferred;
    std::vector<SyncConflict> unresolved_conflicts;
    std::string error_message;
};

/**
 * Remote storage interface
 */
class RemoteStorage {
public:
    virtual ~RemoteStorage() = default;
    
    virtual bool Connect() = 0;
    virtual bool Disconnect() = 0;
    virtual bool IsConnected() const = 0;
    
    virtual std::vector<SyncFileEntry> ListFiles(const std::string& path) = 0;
    virtual bool UploadFile(const std::string& local_path, const std::string& remote_path) = 0;
    virtual bool DownloadFile(const std::string& remote_path, const std::string& local_path) = 0;
    virtual bool DeleteFile(const std::string& remote_path) = 0;
    virtual bool CreateDirectory(const std::string& remote_path) = 0;
    virtual bool DeleteDirectory(const std::string& remote_path) = 0;
    
    virtual std::string GetLastError() const = 0;
};

/**
 * File sync framework
 */
class FileSyncFramework {
public:
    using ProgressCallback = std::function<void(const SyncProgress&)>;
    using ConflictCallback = std::function<ConflictResolution(const SyncConflict&)>;
    
    FileSyncFramework();
    ~FileSyncFramework();
    
    /**
     * Set remote storage
     */
    void SetRemoteStorage(std::unique_ptr<RemoteStorage> storage);
    
    /**
     * Set sync direction
     */
    void SetSyncDirection(SyncDirection direction);
    
    /**
     * Set conflict resolution strategy
     */
    void SetConflictResolution(ConflictResolution resolution);
    
    /**
     * Set progress callback
     */
    void SetProgressCallback(ProgressCallback callback);
    
    /**
     * Set conflict callback (for AskUser resolution)
     */
    void SetConflictCallback(ConflictCallback callback);
    
    /**
     * Add folder to sync
     */
    bool AddSyncFolder(const std::string& local_path, const std::string& remote_path);
    
    /**
     * Remove folder from sync
     */
    bool RemoveSyncFolder(const std::string& local_path);
    
    /**
     * Start sync
     */
    SyncResult StartSync();
    
    /**
     * Pause sync
     */
    bool PauseSync();
    
    /**
     * Resume sync
     */
    bool ResumeSync();
    
    /**
     * Cancel sync
     */
    bool CancelSync();
    
    /**
     * Get current sync status
     */
    SyncStatus GetSyncStatus() const;
    
    /**
     * Calculate file hash
     */
    static std::string CalculateFileHash(const std::string& file_path);
    
    /**
     * Convert path to platform-agnostic format
     */
    static std::string NormalizePath(const std::string& path);
    
    /**
     * Convert path to platform-specific format
     */
    static std::string PlatformizePath(const std::string& path);
    
private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace sago

#endif // SAGO_FILE_SYNC_FRAMEWORK_H