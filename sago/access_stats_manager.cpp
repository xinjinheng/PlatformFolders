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

#include "access_stats_manager.h"
#include <filesystem>
#include <fstream>
#include <algorithm>
#include <stdexcept>
#include <sstream>
#include <iomanip>
#include <mutex>
#include <unordered_map>

namespace sago {

struct AccessStatsManager::Impl {
    std::vector<AccessEvent> access_events;
    CacheCleanupPolicy cleanup_policy;
    bool data_collection_enabled = true;
    bool data_encryption_enabled = false;
    mutable std::mutex events_mutex;
    
    // Get file extension from filename
    std::string GetFileExtension(const std::string& filename) const {
        size_t dot_pos = filename.find_last_of(".");
        if (dot_pos == std::string::npos || dot_pos == filename.size() - 1) {
            return "";
        }
        return filename.substr(dot_pos + 1);
    }
    
    // Group events by folder and time pattern
    std::map<std::string, std::map<std::pair<int, int>, std::vector<AccessEvent>>> GroupEventsByPattern() const {
        std::map<std::string, std::map<std::pair<int, int>, std::vector<AccessEvent>>> groups;
        
        for (const auto& event : access_events) {
            std::chrono::system_clock::time_point tp = event.timestamp;
            std::time_t tt = std::chrono::system_clock::to_time_t(tp);
            std::tm tm = *std::localtime(&tt);
            
            int hour = tm.tm_hour;
            int day_of_week = tm.tm_wday;
            
            std::pair<int, int> time_pattern(hour, day_of_week);
            groups[event.folder_path][time_pattern].push_back(event);
        }
        
        return groups;
    }
    
    // Calculate dominant operation type
    OperationType GetDominantOperation(const std::vector<AccessEvent>& events) const {
        std::map<OperationType, uint64_t> counts;
        
        for (const auto& event : events) {
            counts[event.operation]++;
        }
        
        OperationType dominant = OperationType::Read;
        uint64_t max_count = 0;
        
        for (const auto& pair : counts) {
            if (pair.second > max_count) {
                max_count = pair.second;
                dominant = pair.first;
            }
        }
        
        return dominant;
    }
    
    // Calculate dominant file type
    FileType GetDominantFileType(const std::vector<AccessEvent>& events) const {
        std::map<FileType, uint64_t> counts;
        
        for (const auto& event : events) {
            counts[event.file_type]++;
        }
        
        FileType dominant = FileType::Other;
        uint64_t max_count = 0;
        
        for (const auto& pair : counts) {
            if (pair.second > max_count) {
                max_count = pair.second;
                dominant = pair.first;
            }
        }
        
        return dominant;
    }
};

AccessStatsManager::AccessStatsManager() : pImpl(std::make_unique<Impl>()) {
}

AccessStatsManager::~AccessStatsManager() {
}

void AccessStatsManager::RecordAccess(const AccessEvent& event) {
    if (!pImpl->data_collection_enabled) {
        return;
    }
    
    std::lock_guard<std::mutex> lock(pImpl->events_mutex);
    pImpl->access_events.push_back(event);
}

void AccessStatsManager::RecordAccess(const std::string& folder_path, OperationType operation, const std::string& file_path) {
    if (!pImpl->data_collection_enabled) {
        return;
    }
    
    AccessEvent event;
    event.folder_path = folder_path;
    event.operation = operation;
    event.timestamp = std::chrono::system_clock::now();
    event.file_extension = pImpl->GetFileExtension(file_path);
    event.file_type = GetFileTypeFromExtension(event.file_extension);
    
    try {
        if (std::filesystem::exists(file_path)) {
            event.file_size = std::filesystem::file_size(file_path);
        } else {
            event.file_size = 0;
        }
    } catch (...) {
        event.file_size = 0;
    }
    
    RecordAccess(event);
}

std::vector<BehaviorPattern> AccessStatsManager::AnalyzeBehaviorPatterns() const {
    std::lock_guard<std::mutex> lock(pImpl->events_mutex);
    
    auto groups = pImpl->GroupEventsByPattern();
    std::vector<BehaviorPattern> patterns;
    
    for (const auto& folder_group : groups) {
        const std::string& folder_path = folder_group.first;
        
        for (const auto& time_group : folder_group.second) {
            const std::pair<int, int>& time_pattern = time_group.first;
            const std::vector<AccessEvent>& events = time_group.second;
            
            BehaviorPattern pattern;
            pattern.folder_path = folder_path;
            pattern.hour_of_day = time_pattern.first;
            pattern.day_of_week = time_pattern.second;
            pattern.dominant_operation = pImpl->GetDominantOperation(events);
            pattern.dominant_file_type = pImpl->GetDominantFileType(events);
            pattern.access_count = events.size();
            pattern.confidence = 1.0; // Simplified
            
            patterns.push_back(pattern);
        }
    }
    
    // Sort by confidence and access count
    std::sort(patterns.begin(), patterns.end(), 
        [](const BehaviorPattern& a, const BehaviorPattern& b) {
            if (a.confidence != b.confidence) {
                return a.confidence > b.confidence;
            }
            return a.access_count > b.access_count;
        });
    
    return patterns;
}

std::vector<StorageRecommendation> AccessStatsManager::GetRecommendedPaths(FileType file_type) const {
    std::lock_guard<std::mutex> lock(pImpl->events_mutex);
    
    std::map<std::string, uint64_t> folder_scores;
    
    for (const auto& event : pImpl->access_events) {
        if (event.file_type == file_type) {
            folder_scores[event.folder_path]++;
        }
    }
    
    std::vector<StorageRecommendation> recommendations;
    
    for (const auto& pair : folder_scores) {
        StorageRecommendation rec;
        rec.folder_path = pair.first;
        rec.score = static_cast<double>(pair.second);
        rec.access_frequency = pair.second;
        rec.reason = "Frequently used for this file type";
        recommendations.push_back(rec);
    }
    
    // Sort by score descending
    std::sort(recommendations.begin(), recommendations.end(), 
        [](const StorageRecommendation& a, const StorageRecommendation& b) {
            return a.score > b.score;
        });
    
    return recommendations;
}

std::vector<StorageRecommendation> AccessStatsManager::GetRecommendedPaths(const std::string& file_extension) const {
    FileType file_type = GetFileTypeFromExtension(file_extension);
    return GetRecommendedPaths(file_type);
}

void AccessStatsManager::SetCacheCleanupPolicy(const CacheCleanupPolicy& policy) {
    pImpl->cleanup_policy = policy;
}

CacheCleanupPolicy AccessStatsManager::GetCacheCleanupPolicy() const {
    return pImpl->cleanup_policy;
}

size_t AccessStatsManager::CleanupCache(const std::string& cache_folder) const {
    if (!pImpl->cleanup_policy.enabled) {
        return 0;
    }
    
    // Note: std::filesystem is C++17. For C++11 compatibility, use platform-specific APIs
    // This implementation is a placeholder and will be updated with proper C++11 compatible code
    return 0;
}

void AccessStatsManager::SetDataCollectionEnabled(bool enabled) {
    pImpl->data_collection_enabled = enabled;
}

bool AccessStatsManager::IsDataCollectionEnabled() const {
    return pImpl->data_collection_enabled;
}

void AccessStatsManager::SetDataEncryptionEnabled(bool enabled) {
    pImpl->data_encryption_enabled = enabled;
}

bool AccessStatsManager::IsDataEncryptionEnabled() const {
    return pImpl->data_encryption_enabled;
}

bool AccessStatsManager::SaveStatistics(const std::string& filename) const {
    std::lock_guard<std::mutex> lock(pImpl->events_mutex);
    
    try {
        std::ofstream file(filename);
        if (!file.is_open()) {
            return false;
        }
        
        // Write header
        file << "# Access Statistics" << std::endl;
        file << "# Format: folder_path|operation|file_type|timestamp|file_extension|file_size" << std::endl;
        
        for (const auto& event : pImpl->access_events) {
            std::time_t tt = std::chrono::system_clock::to_time_t(event.timestamp);
            
            file << event.folder_path << "|";
            file << static_cast<int>(event.operation) << "|";
            file << static_cast<int>(event.file_type) << "|";
            file << std::put_time(std::localtime(&tt), "%Y-%m-%d %H:%M:%S") << "|";
            file << event.file_extension << "|";
            file << event.file_size << std::endl;
        }
        
        return true;
    } catch (const std::exception& e) {
        return false;
    }
}

bool AccessStatsManager::LoadStatistics(const std::string& filename) {
    std::lock_guard<std::mutex> lock(pImpl->events_mutex);
    
    try {
        std::ifstream file(filename);
        if (!file.is_open()) {
            return false;
        }
        
        std::string line;
        while (std::getline(file, line)) {
            // Skip comments and empty lines
            if (line.empty() || line[0] == '#') {
                continue;
            }
            
            // Parse line
            size_t pos1 = line.find('|');
            size_t pos2 = line.find('|', pos1 + 1);
            size_t pos3 = line.find('|', pos2 + 1);
            size_t pos4 = line.find('|', pos3 + 1);
            size_t pos5 = line.find('|', pos4 + 1);
            
            if (pos1 == std::string::npos || pos2 == std::string::npos || pos3 == std::string::npos || pos4 == std::string::npos || pos5 == std::string::npos) {
                continue;
            }
            
            AccessEvent event;
            event.folder_path = line.substr(0, pos1);
            event.operation = static_cast<OperationType>(std::stoi(line.substr(pos1 + 1, pos2 - pos1 - 1)));
            event.file_type = static_cast<FileType>(std::stoi(line.substr(pos2 + 1, pos3 - pos2 - 1)));
            
            std::string timestamp_str = line.substr(pos3 + 1, pos4 - pos3 - 1);
            std::tm tm = {};
            std::istringstream ss(timestamp_str);
            ss >> std::get_time(&tm, "%Y-%m-%d %H:%M:%S");
            event.timestamp = std::chrono::system_clock::from_time_t(std::mktime(&tm));
            
            event.file_extension = line.substr(pos4 + 1, pos5 - pos4 - 1);
            event.file_size = std::stoull(line.substr(pos5 + 1));
            
            pImpl->access_events.push_back(event);
        }
        
        return true;
    } catch (const std::exception& e) {
        return false;
    }
}

void AccessStatsManager::ClearStatistics() {
    std::lock_guard<std::mutex> lock(pImpl->events_mutex);
    pImpl->access_events.clear();
}

FileType AccessStatsManager::GetFileTypeFromExtension(const std::string& extension) {
    std::string ext = extension;
    std::transform(ext.begin(), ext.end(), ext.begin(), ::tolower);
    
    // Document types
    const std::set<std::string> document_extensions = {
        "txt", "doc", "docx", "odt", "pdf", "rtf", "tex", "md", "html", "htm", "xml", "json"
    };
    
    // Image types
    const std::set<std::string> image_extensions = {
        "jpg", "jpeg", "png", "gif", "bmp", "tiff", "tif", "svg", "ico", "webp"
    };
    
    // Audio types
    const std::set<std::string> audio_extensions = {
        "mp3", "wav", "ogg", "flac", "aac", "wma", "m4a"
    };
    
    // Video types
    const std::set<std::string> video_extensions = {
        "mp4", "avi", "mkv", "mov", "wmv", "flv", "webm", "mpeg"
    };
    
    // Archive types
    const std::set<std::string> archive_extensions = {
        "zip", "rar", "7z", "tar", "gz", "bz2", "xz", "iso"
    };
    
    // Executable types
    const std::set<std::string> executable_extensions = {
        "exe", "dll", "so", "dylib", "bin", "sh", "bat", "cmd"
    };
    
    if (document_extensions.find(ext) != document_extensions.end()) {
        return FileType::Document;
    } else if (image_extensions.find(ext) != image_extensions.end()) {
        return FileType::Image;
    } else if (audio_extensions.find(ext) != audio_extensions.end()) {
        return FileType::Audio;
    } else if (video_extensions.find(ext) != video_extensions.end()) {
        return FileType::Video;
    } else if (archive_extensions.find(ext) != archive_extensions.end()) {
        return FileType::Archive;
    } else if (executable_extensions.find(ext) != executable_extensions.end()) {
        return FileType::Executable;
    } else {
        return FileType::Other;
    }
}

FileType AccessStatsManager::GetFileTypeFromFilename(const std::string& filename) {
    size_t dot_pos = filename.find_last_of(".");
    if (dot_pos == std::string::npos || dot_pos == filename.size() - 1) {
        return FileType::Other;
    }
    
    std::string extension = filename.substr(dot_pos + 1);
    return GetFileTypeFromExtension(extension);
}

} // namespace sago