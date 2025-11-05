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

#ifndef SAGO_FOLDER_PERMISSION_PROXY_H
#define SAGO_FOLDER_PERMISSION_PROXY_H

#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <cstdint>

namespace sago {

/**
 * @brief Permission types for folder access
 */
enum class PermissionType {
    Read = 0x01,       ///< Read access
    Write = 0x02,      ///< Write access
    CreateSubdir = 0x04, ///< Create subdirectories
    Full = Read | Write | CreateSubdir ///< Full access
};

/**
 * @brief Permission validity duration
 */
enum class PermissionDuration {
    SingleUse,         ///< Valid for a single operation
    Session,           ///< Valid for the current session
    Permanent          ///< Valid permanently
};

/**
 * @brief Permission status
 */
enum class PermissionStatus {
    Granted,           ///< Permission is granted
    Denied,            ///< Permission is denied
    Pending,           ///< Permission request is pending user response
    Expired,           ///< Permission has expired
    Revoked            ///< Permission has been revoked
};

/**
 * @brief Permission request result
 */
struct PermissionRequestResult {
    PermissionStatus status = PermissionStatus::Denied;
    std::string request_id;
    std::string error_message;
};

/**
 * @brief Permission entry
 */
struct PermissionEntry {
    std::string folder_path;
    PermissionType permissions = PermissionType::Read;
    PermissionDuration duration = PermissionDuration::SingleUse;
    PermissionStatus status = PermissionStatus::Granted;
    std::chrono::system_clock::time_point granted_time;
    std::chrono::system_clock::time_point expiry_time;
    std::string app_identifier;
    std::string user_identifier;
};

/**
 * @brief Authorization history entry
 */
struct AuthHistoryEntry {
    std::string folder_path;
    PermissionType permissions;
    PermissionStatus result;
    std::chrono::system_clock::time_point timestamp;
    std::string app_identifier;
    std::string reason;
};

/**
 * @brief Permission proxy interface for accessing special folders in restricted environments
 */
class FolderPermissionProxy {
public:
    FolderPermissionProxy();
    ~FolderPermissionProxy();
    
    // Delete copy constructor and assignment operator
    FolderPermissionProxy(const FolderPermissionProxy&) = delete;
    FolderPermissionProxy& operator=(const FolderPermissionProxy&) = delete;
    
    /**
     * @brief Request permission to access a folder
     * @param folder_path Path to the folder
     * @param permissions Requested permissions
     * @param duration Requested permission duration
     * @param reason Reason for requesting permission
     * @return Permission request result
     */
    PermissionRequestResult RequestPermission(
        const std::string& folder_path,
        PermissionType permissions,
        PermissionDuration duration,
        const std::string& reason = ""
    );
    
    /**
     * @brief Check if permission is granted for a folder
     * @param folder_path Path to the folder
     * @param permissions Permissions to check
     * @return Permission status
     */
    PermissionStatus CheckPermission(
        const std::string& folder_path,
        PermissionType permissions
    );
    
    /**
     * @brief Revoke permission for a folder
     * @param folder_path Path to the folder
     * @return True if permission was revoked, false otherwise
     */
    bool RevokePermission(const std::string& folder_path);
    
    /**
     * @brief Get all permission entries
     * @return List of permission entries
     */
    std::vector<PermissionEntry> GetPermissionEntries() const;
    
    /**
     * @brief Get authorization history
     * @param limit Maximum number of entries to return
     * @return List of authorization history entries
     */
    std::vector<AuthHistoryEntry> GetAuthHistory(size_t limit = 100) const;
    
    /**
     * @brief Clear authorization history
     * @return True if history was cleared, false otherwise
     */
    bool ClearAuthHistory();
    
    /**
     * @brief Set application identifier
     * @param app_id Application identifier
     */
    void SetAppIdentifier(const std::string& app_id);
    
    /**
     * @brief Get application identifier
     * @return Application identifier
     */
    std::string GetAppIdentifier() const;
    
    /**
     * @brief Check if the proxy is available
     * @return True if proxy is available, false otherwise
     */
    bool IsProxyAvailable() const;
    
    /**
     * @brief Set user identifier
     * @param user_id User identifier
     */
    void SetUserIdentifier(const std::string& user_id);
    
    /**
     * @brief Get user identifier
     * @return User identifier
     */
    std::string GetUserIdentifier() const;
    
    /**
     * @brief Grant permission programmatically (for testing purposes)
     * @param folder_path Path to the folder
     * @param permissions Permissions to grant
     * @param duration Permission duration
     */
    void GrantPermission(
        const std::string& folder_path,
        PermissionType permissions,
        PermissionDuration duration
    );
    
private:
    class Impl;
    std::unique_ptr<Impl> pImpl;
};

/**
 * @brief Bitwise OR operator for PermissionType
 * @param lhs Left-hand side
 * @param rhs Right-hand side
 * @return Combined permissions
 */
inline PermissionType operator|(PermissionType lhs, PermissionType rhs) {
    return static_cast<PermissionType>(static_cast<uint32_t>(lhs) | static_cast<uint32_t>(rhs));
}

/**
 * @brief Bitwise AND operator for PermissionType
 * @param lhs Left-hand side
 * @param rhs Right-hand side
 * @return True if both permissions are set
 */
inline bool operator&(PermissionType lhs, PermissionType rhs) {
    return (static_cast<uint32_t>(lhs) & static_cast<uint32_t>(rhs)) != 0;
}

/**
 * @brief Bitwise OR assignment operator for PermissionType
 * @param lhs Left-hand side
 * @param rhs Right-hand side
 * @return Reference to lhs
 */
inline PermissionType& operator|=(PermissionType& lhs, PermissionType rhs) {
    lhs = lhs | rhs;
    return lhs;
}

} // namespace sago

#endif // SAGO_FOLDER_PERMISSION_PROXY_H