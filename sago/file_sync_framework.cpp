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

#include "file_sync_framework.h"
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <thread>
#include <mutex>

// For hash calculation
#include <openssl/sha.h>

namespace sago {

struct FileSyncFramework::Impl {
    std::unique_ptr<RemoteStorage> remote_storage;
    SyncDirection sync_direction = SyncDirection::Bidirectional;
    ConflictResolution conflict_resolution = ConflictResolution::KeepLocal;
    ProgressCallback progress_callback;
    ConflictCallback conflict_callback;
    std::map<std::string, std::string> sync_folders;
    SyncStatus sync_status = SyncStatus::Idle;
    std::mutex status_mutex;
    
    // Calculate SHA256 hash of a file
    std::string CalculateSHA256(const std::string& file_path) {
        std::ifstream file(file_path, std::ios::binary);
        if (!file) {
            return "";
        }
        
        SHA256_CTX sha256;
        SHA256_Init(&sha256);
        
        char buffer[8192];
        while (file.read(buffer, sizeof(buffer))) {
            SHA256_Update(&sha256, buffer, file.gcount());
        }
        if (file.gcount() > 0) {
            SHA256_Update(&sha256, buffer, file.gcount());
        }
        
        unsigned char hash[SHA256_DIGEST_LENGTH];
        SHA256_Final(hash, &sha256);
        
        std::stringstream ss;
        for (int i = 0; i < SHA256_DIGEST_LENGTH; ++i) {
            ss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(hash[i]);
        }
        
        return ss.str();
    }
    
    // List local files recursively
    std::vector<SyncFileEntry> ListLocalFiles(const std::string& path) {
        std::vector<SyncFileEntry> result;
        
        for (const auto& entry : std::filesystem::recursive_directory_iterator(path)) {
            SyncFileEntry file_entry;
            file_entry.path = entry.path().string();
            file_entry.is_directory = entry.is_directory();
            
            if (!file_entry.is_directory) {
                file_entry.size = std::filesystem::file_size(entry.path());
                file_entry.modified_time = std::filesystem::last_write_time(entry.path());
                file_entry.hash = CalculateSHA256(file_entry.path);
            }
            
            result.push_back(file_entry);
        }
        
        return result;
    }
    
    // Resolve conflict
    ConflictResolution ResolveConflict(const SyncConflict& conflict) {
        if (conflict_resolution == ConflictResolution::AskUser) {
            if (conflict_callback) {
                return conflict_callback(conflict);
            }
            return ConflictResolution::KeepLocal;
        }
        return conflict_resolution;
    }
};

FileSyncFramework::FileSyncFramework() : pImpl(std::make_unique<Impl>()) {
}

FileSyncFramework::~FileSyncFramework() {
}

void FileSyncFramework::SetRemoteStorage(std::unique_ptr<RemoteStorage> storage) {
    pImpl->remote_storage = std::move(storage);
}

void FileSyncFramework::SetSyncDirection(SyncDirection direction) {
    pImpl->sync_direction = direction;
}

void FileSyncFramework::SetConflictResolution(ConflictResolution resolution) {
    pImpl->conflict_resolution = resolution;
}

void FileSyncFramework::SetProgressCallback(ProgressCallback callback) {
    pImpl->progress_callback = callback;
}

void FileSyncFramework::SetConflictCallback(ConflictCallback callback) {
    pImpl->conflict_callback = callback;
}

bool FileSyncFramework::AddSyncFolder(const std::string& local_path, const std::string& remote_path) {
    std::string normalized_local = NormalizePath(local_path);
    std::string normalized_remote = NormalizePath(remote_path);
    
    if (!std::filesystem::exists(normalized_local)) {
        return false;
    }
    
    pImpl->sync_folders[normalized_local] = normalized_remote;
    return true;
}

bool FileSyncFramework::RemoveSyncFolder(const std::string& local_path) {
    std::string normalized_local = NormalizePath(local_path);
    return pImpl->sync_folders.erase(normalized_local) > 0;
}

SyncResult FileSyncFramework::StartSync() {
    SyncResult result;
    result.status = SyncStatus::Failed;
    
    {   
        std::lock_guard<std::mutex> lock(pImpl->status_mutex);
        if (pImpl->sync_status != SyncStatus::Idle) {
            result.error_message = "Sync already in progress";
            return result;
        }
        pImpl->sync_status = SyncStatus::Running;
    }
    
    try {
        // Check if remote storage is set
        if (!pImpl->remote_storage) {
            result.error_message = "No remote storage set";
            return result;
        }
        
        // Connect to remote storage
        if (!pImpl->remote_storage->Connect()) {
            result.error_message = "Failed to connect to remote storage: " + pImpl->remote_storage->GetLastError();
            return result;
        }
        
        // Process each sync folder
        for (const auto& pair : pImpl->sync_folders) {
            const std::string& local_folder = pair.first;
            const std::string& remote_folder = pair.second;
            
            // List local and remote files
            auto local_files = pImpl->ListLocalFiles(local_folder);
            auto remote_files = pImpl->remote_storage->ListFiles(remote_folder);
            
            // Build file maps
            std::map<std::string, SyncFileEntry> local_file_map;
            for (const auto& file : local_files) {
                std::string relative_path = file.path.substr(local_folder.size());
                local_file_map[relative_path] = file;
            }
            
            std::map<std::string, SyncFileEntry> remote_file_map;
            for (const auto& file : remote_files) {
                std::string relative_path = file.path.substr(remote_folder.size());
                remote_file_map[relative_path] = file;
            }
            
            // Sync files
            uint64_t total_files = std::max(local_files.size(), remote_files.size());
            uint64_t completed_files = 0;
            
            // Process local files not in remote
            for (const auto& pair : local_file_map) {
                const std::string& relative_path = pair.first;
                const SyncFileEntry& local_file = pair.second;
                
                if (remote_file_map.find(relative_path) == remote_file_map.end()) {
                    // Upload file
                    if (pImpl->sync_direction != SyncDirection::Download) {
                        std::string remote_path = remote_folder + relative_path;
                        if (local_file.is_directory) {
                            pImpl->remote_storage->CreateDirectory(remote_path);
                        } else {
                            pImpl->remote_storage->UploadFile(local_file.path, remote_path);
                            result.files_synced++;
                            result.bytes_transferred += local_file.size;
                        }
                    }
                }
                
                completed_files++;
                
                // Update progress
                if (pImpl->progress_callback) {
                    SyncProgress progress;
                    progress.current_file = local_file.path;
                    progress.total_files = total_files;
                    progress.completed_files = completed_files;
                    progress.percentage = (static_cast<double>(completed_files) / total_files) * 100.0;
                    progress.status = SyncStatus::Running;
                    pImpl->progress_callback(progress);
                }
            }
            
            // Process remote files not in local
            for (const auto& pair : remote_file_map) {
                const std::string& relative_path = pair.first;
                const SyncFileEntry& remote_file = pair.second;
                
                if (local_file_map.find(relative_path) == local_file_map.end()) {
                    // Download file
                    if (pImpl->sync_direction != SyncDirection::Upload) {
                        std::string local_path = local_folder + relative_path;
                        if (remote_file.is_directory) {
                            std::filesystem::create_directories(local_path);
                        } else {
                            pImpl->remote_storage->DownloadFile(remote_file.path, local_path);
                            result.files_synced++;
                            result.bytes_transferred += remote_file.size;
                        }
                    }
                } else {
                    // Both exist - check if need to sync
                    const SyncFileEntry& local_file = local_file_map[relative_path];
                    
                    if (!local_file.is_directory && !remote_file.is_directory) {
                        bool need_sync = false;
                        
                        if (local_file.hash != remote_file.hash) {
                            need_sync = true;
                        } else if (local_file.size != remote_file.size) {
                            need_sync = true;
                        }
                        
                        if (need_sync) {
                            // Resolve conflict
                            SyncConflict conflict;
                            conflict.local_path = local_file.path;
                            conflict.remote_path = remote_file.path;
                            conflict.local_file = local_file;
                            conflict.remote_file = remote_file;
                            
                            ConflictResolution resolution = pImpl->ResolveConflict(conflict);
                            
                            switch (resolution) {
                                case ConflictResolution::KeepLocal:
                                    if (pImpl->sync_direction != SyncDirection::Download) {
                                        pImpl->remote_storage->UploadFile(local_file.path, remote_file.path);
                                        result.files_synced++;
                                        result.bytes_transferred += local_file.size;
                                    }
                                    break;
                                    
                                case ConflictResolution::KeepRemote:
                                    if (pImpl->sync_direction != SyncDirection::Upload) {
                                        pImpl->remote_storage->DownloadFile(remote_file.path, local_file.path);
                                        result.files_synced++;
                                        result.bytes_transferred += remote_file.size;
                                    }
                                    break;
                                    
                                case ConflictResolution::Merge:
                                    // Simplified merge - keep both
                                    if (pImpl->sync_direction != SyncDirection::Download) {
                                        std::string remote_path = remote_file.path + ".local";
                                        pImpl->remote_storage->UploadFile(local_file.path, remote_path);
                                        result.files_synced++;
                                        result.bytes_transferred += local_file.size;
                                    }
                                    if (pImpl->sync_direction != SyncDirection::Upload) {
                                        std::string local_path = local_file.path + ".remote";
                                        pImpl->remote_storage->DownloadFile(remote_file.path, local_path);
                                        result.files_synced++;
                                        result.bytes_transferred += remote_file.size;
                                    }
                                    break;
                                    
                                case ConflictResolution::CreateCopy:
                                    if (pImpl->sync_direction != SyncDirection::Download) {
                                        std::string remote_path = remote_file.path + ".conflict";
                                        pImpl->remote_storage->UploadFile(local_file.path, remote_path);
                                        result.files_synced++;
                                        result.bytes_transferred += local_file.size;
                                    }
                                    break;
                                    
                                default:
                                    break;
                            }
                        }
                    }
                }
                
                completed_files++;
                
                // Update progress
                if (pImpl->progress_callback) {
                    SyncProgress progress;
                    progress.current_file = remote_file.path;
                    progress.total_files = total_files;
                    progress.completed_files = completed_files;
                    progress.percentage = (static_cast<double>(completed_files) / total_files) * 100.0;
                    progress.status = SyncStatus::Running;
                    pImpl->progress_callback(progress);
                }
            }
        }
        
        // Disconnect from remote storage
        pImpl->remote_storage->Disconnect();
        
        result.status = SyncStatus::Completed;
        
    } catch (const std::exception& e) {
        result.error_message = "Sync failed: " + std::string(e.what());
        result.status = SyncStatus::Failed;
    }
    
    {   
        std::lock_guard<std::mutex> lock(pImpl->status_mutex);
        pImpl->sync_status = SyncStatus::Idle;
    }
    
    return result;
}

bool FileSyncFramework::PauseSync() {
    std::lock_guard<std::mutex> lock(pImpl->status_mutex);
    if (pImpl->sync_status == SyncStatus::Running) {
        pImpl->sync_status = SyncStatus::Paused;
        return true;
    }
    return false;
}

bool FileSyncFramework::ResumeSync() {
    std::lock_guard<std::mutex> lock(pImpl->status_mutex);
    if (pImpl->sync_status == SyncStatus::Paused) {
        pImpl->sync_status = SyncStatus::Running;
        return true;
    }
    return false;
}

bool FileSyncFramework::CancelSync() {
    std::lock_guard<std::mutex> lock(pImpl->status_mutex);
    if (pImpl->sync_status == SyncStatus::Running || pImpl->sync_status == SyncStatus::Paused) {
        pImpl->sync_status = SyncStatus::Cancelled;
        return true;
    }
    return false;
}

SyncStatus FileSyncFramework::GetSyncStatus() const {
    std::lock_guard<std::mutex> lock(pImpl->status_mutex);
    return pImpl->sync_status;
}

std::string FileSyncFramework::CalculateFileHash(const std::string& file_path) {
    FileSyncFramework fs;
    return fs.pImpl->CalculateSHA256(file_path);
}

std::string FileSyncFramework::NormalizePath(const std::string& path) {
    std::string normalized = path;
    
    // Replace backslashes with forward slashes
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    
    // Remove duplicate slashes
    size_t pos = 0;
    while ((pos = normalized.find("//", pos)) != std::string::npos) {
        normalized.erase(pos, 1);
    }
    
    return normalized;
}

std::string FileSyncFramework::PlatformizePath(const std::string& path) {
    std::string platformized = path;
    
#ifdef _WIN32
    // Replace forward slashes with backslashes
    std::replace(platformized.begin(), platformized.end(), '/', '\\');
#endif
    
    return platformized;
}

} // namespace sago