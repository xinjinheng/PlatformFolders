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

#include "folder_permission_proxy.h"
#include <vector>
#include <chrono>
#include <algorithm>
#include <string>
#include <sstream>
#include <cstdint>
#include <memory>
#include <mutex>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <Security/Security.h>
#elif defined(__linux__)
#include <dbus/dbus.h>
#endif

namespace sago {

struct FolderPermissionProxy::Impl {
    std::vector<PermissionEntry> permission_entries;
    std::vector<AuthHistoryEntry> auth_history;
    std::string app_id;
    std::string user_id;
    bool proxy_available = true;
    mutable std::mutex entries_mutex;
    mutable std::mutex history_mutex;
    
    // Check if permission entry is expired
    bool IsPermissionExpired(const PermissionEntry& entry) const {
        if (entry.duration == PermissionDuration::Permanent) {
            return false;
        }
        auto now = std::chrono::system_clock::now();
        return now > entry.expiry_time;
    }
    
    // Get current permission status for a folder and permissions
    PermissionStatus GetPermissionStatus(const std::string& folder_path, PermissionType permissions) const {
        std::lock_guard<std::mutex> lock(entries_mutex);
        
        for (const auto& entry : permission_entries) {
            if (entry.folder_path == folder_path) {
                if (IsPermissionExpired(entry)) {
                    return PermissionStatus::Expired;
                }
                if ((entry.permissions & permissions) == permissions) {
                    return entry.status;
                }
            }
        }
        return PermissionStatus::Denied;
    }
    
    // Platform-specific permission request implementation
    PermissionStatus RequestPlatformPermission(
        const std::string& folder_path,
        PermissionType permissions,
        const std::string& reason) {
        
        // Default to granted for demonstration purposes
        // In real implementation, this would contain platform-specific code
        
        #ifdef _WIN32
        // Windows implementation using COM interfaces or Win32 API
        // For example: SHGetKnownFolderPath with appropriate flags, or IFileDialog for user selection
        return PermissionStatus::Granted;
        
        #elif defined(__APPLE__)
        // macOS implementation using XPC services or Security framework
        // For example: NSOpenPanel for folder selection in sandboxed apps
        return PermissionStatus::Granted;
        
        #elif defined(__linux__)
        // Linux implementation using DBus services
        // For example: Communicate with a system DBus service to request permissions
        return PermissionStatus::Granted;
        
        #else
        // Fallback for other platforms
        return PermissionStatus::Granted;
        #endif
    }
};

FolderPermissionProxy::FolderPermissionProxy() : pImpl(new Impl()) {
}

FolderPermissionProxy::~FolderPermissionProxy() {
}

PermissionRequestResult FolderPermissionProxy::RequestPermission(
    const std::string& folder_path,
    PermissionType permissions,
    PermissionDuration duration,
    const std::string& reason) {
    
    PermissionRequestResult result;
    
    // Generate a unique request ID
    auto now = std::chrono::system_clock::now();
    result.request_id = "req_" + std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count());
    
    // Add to authorization history
    AuthHistoryEntry history_entry;
    history_entry.folder_path = folder_path;
    history_entry.permissions = permissions;
    history_entry.timestamp = now;
    history_entry.app_identifier = pImpl->app_id;
    history_entry.reason = reason;
    
    // Check if permission is already granted
    PermissionStatus current_status = CheckPermission(folder_path, permissions);
    if (current_status == PermissionStatus::Granted) {
        result.status = PermissionStatus::Granted;
        history_entry.result = PermissionStatus::Granted;
        
        std::lock_guard<std::mutex> lock(pImpl->history_mutex);
        pImpl->auth_history.push_back(history_entry);
        return result;
    }
    
    // Request permission from the platform
    PermissionStatus platform_result = pImpl->RequestPlatformPermission(folder_path, permissions, reason);
    result.status = platform_result;
    history_entry.result = platform_result;
    
    std::lock_guard<std::mutex> lock_history(pImpl->history_mutex);
    pImpl->auth_history.push_back(history_entry);
    
    if (platform_result == PermissionStatus::Granted) {
        // Add permission entry
        PermissionEntry entry;
        entry.folder_path = folder_path;
        entry.permissions = permissions;
        entry.duration = duration;
        entry.status = PermissionStatus::Granted;
        entry.granted_time = now;
        
        // Set expiry time based on duration
        if (duration == PermissionDuration::SingleUse) {
            // Single use permission expires immediately
            entry.expiry_time = now;
        } else if (duration == PermissionDuration::Session) {
            // Session permission expires after 24 hours (simulation)
            entry.expiry_time = now + std::chrono::hours(24);
        } else {
            // Permanent permission (expires in 100 years)
            entry.expiry_time = now + std::chrono::hours(24 * 365 * 100);
        }
        
        entry.app_identifier = pImpl->app_id;
        entry.user_identifier = pImpl->user_id;
        
        std::lock_guard<std::mutex> lock_entries(pImpl->entries_mutex);
        pImpl->permission_entries.push_back(entry);
    }
    
    return result;
}

PermissionStatus FolderPermissionProxy::CheckPermission(
    const std::string& folder_path,
    PermissionType permissions) {
    
    return pImpl->GetPermissionStatus(folder_path, permissions);
}

bool FolderPermissionProxy::RevokePermission(const std::string& folder_path) {
    std::lock_guard<std::mutex> lock(pImpl->entries_mutex);
    
    auto it = std::remove_if(pImpl->permission_entries.begin(), pImpl->permission_entries.end(),
        [&folder_path](const PermissionEntry& entry) {
            return entry.folder_path == folder_path;
        });
    
    if (it != pImpl->permission_entries.end()) {
        pImpl->permission_entries.erase(it, pImpl->permission_entries.end());
        return true;
    }
    return false;
}

std::vector<PermissionEntry> FolderPermissionProxy::GetPermissionEntries() const {
    std::lock_guard<std::mutex> lock(pImpl->entries_mutex);
    return pImpl->permission_entries;
}

std::vector<AuthHistoryEntry> FolderPermissionProxy::GetAuthHistory(size_t limit) const {
    std::lock_guard<std::mutex> lock(pImpl->history_mutex);
    
    std::vector<AuthHistoryEntry> result;
    size_t count = 0;
    
    // Return entries in reverse chronological order (most recent first)
    for (auto it = pImpl->auth_history.rbegin(); it != pImpl->auth_history.rend() && count < limit; ++it, ++count) {
        result.push_back(*it);
    }
    
    return result;
}

bool FolderPermissionProxy::ClearAuthHistory() {
    std::lock_guard<std::mutex> lock(pImpl->history_mutex);
    pImpl->auth_history.clear();
    return true;
}

void FolderPermissionProxy::SetAppIdentifier(const std::string& app_id) {
    pImpl->app_id = app_id;
}

std::string FolderPermissionProxy::GetAppIdentifier() const {
    return pImpl->app_id;
}

bool FolderPermissionProxy::IsProxyAvailable() const {
    return pImpl->proxy_available;
}

void FolderPermissionProxy::SetUserIdentifier(const std::string& user_id) {
    pImpl->user_id = user_id;
}

std::string FolderPermissionProxy::GetUserIdentifier() const {
    return pImpl->user_id;
}

void FolderPermissionProxy::GrantPermission(
    const std::string& folder_path,
    PermissionType permissions,
    PermissionDuration duration) {
    
    auto now = std::chrono::system_clock::now();
    
    PermissionEntry entry;
    entry.folder_path = folder_path;
    entry.permissions = permissions;
    entry.duration = duration;
    entry.status = PermissionStatus::Granted;
    entry.granted_time = now;
    
    // Set expiry time
    if (duration == PermissionDuration::SingleUse) {
        entry.expiry_time = now;
    } else if (duration == PermissionDuration::Session) {
        entry.expiry_time = now + std::chrono::hours(24);
    } else {
        entry.expiry_time = now + std::chrono::hours(24 * 365 * 100);
    }
    
    entry.app_identifier = pImpl->app_id;
    entry.user_identifier = pImpl->user_id;
    
    std::lock_guard<std::mutex> lock(pImpl->entries_mutex);
    pImpl->permission_entries.push_back(entry);
}

} // namespace sago