/*
Example program to demonstrate the usage of PlatformFolders with new features
*/

#include <sago/platform_folders.h>
#include <sago/folder_priority_manager.h>
#include <sago/virtual_folder_manager.h>
#include <sago/access_stats_manager.h>
#include <sago/folder_permission_proxy.h>
#include <iostream>
#include <string>
#include <vector>

int main() {
    std::cout << "=== PlatformFolders Example ===\n";
    
    // 1. Basic platform folders usage
    std::cout << "\n1. Basic Platform Folders:\n";
    std::cout << "Data Home: " << sago::getDataHome() << std::endl;
    std::cout << "Config Home: " << sago::getConfigHome() << std::endl;
    std::cout << "Cache Dir: " << sago::getCacheDir() << std::endl;
    std::cout << "Documents Folder: " << sago::getDocumentsFolder() << std::endl;
    std::cout << "Desktop Folder: " << sago::getDesktopFolder() << std::endl;
    std::cout << "Download Folder: " << sago::getDownloadFolder() << std::endl;
    
    // 2. Folder Priority Manager
    std::cout << "\n2. Folder Priority Manager:\n";
    sago::FolderPriorityManager priority_manager;
    
    // Note: FolderPriorityManager uses string identifiers for folders
    // Example: "documents", "config", "cache", etc.
    // It doesn't use the FolderType enum like the basic platform_folders functions
    std::cout << "FolderPriorityManager initialized" << std::endl;
    
    // 3. Virtual Folder Manager
    std::cout << "\n3. Virtual Folder Manager:\n";
    sago::VirtualFolderManager virtual_manager;
    
    // Create virtual folders with empty physical paths
    virtual_manager.CreateVirtualFolder("/MediaLibrary", {});
    virtual_manager.CreateVirtualFolder("/MediaLibrary/Images", {});
    virtual_manager.CreateVirtualFolder("/MediaLibrary/Music", {});
    
    // Add physical paths
    virtual_manager.AddPhysicalPath("/MediaLibrary/Images", sago::getPicturesFolder());
    virtual_manager.AddPhysicalPath("/MediaLibrary/Music", sago::getMusicFolder());
    
    // Resolve virtual path
    std::vector<std::string> physical_paths = virtual_manager.ResolveVirtualPath("/MediaLibrary/Images");
    std::cout << "Virtual path /MediaLibrary/Images resolves to: " << std::endl;
    for (const auto& path : physical_paths) {
        std::cout << "  - " << path << std::endl;
    }
    
    // 4. Access Stats Manager
    std::cout << "\n4. Access Stats Manager:\n";
    sago::AccessStatsManager stats_manager;
    
    // Record access events
    stats_manager.RecordAccess(sago::getDocumentsFolder(), sago::OperationType::Read, "test.txt");
    stats_manager.RecordAccess(sago::getDownloadFolder(), sago::OperationType::Write, "image.jpg");
    stats_manager.RecordAccess(sago::getMusicFolder(), sago::OperationType::Read, "song.mp3");
    
    // Get recommended paths
    std::vector<sago::StorageRecommendation> recs = stats_manager.GetRecommendedPaths(sago::FileType::Image);
    std::cout << "Recommended paths for Image files: " << std::endl;
    for (const auto& rec : recs) {
        std::cout << "  - " << rec.folder_path << " (score: " << rec.score << ")" << std::endl;
    }
    
    // 5. Folder Permission Proxy
    std::cout << "\n5. Folder Permission Proxy:\n";
    sago::FolderPermissionProxy permission_proxy;
    
    // Set app identifier
    permission_proxy.SetAppIdentifier("com.example.PlatformFoldersDemo");
    
    // Request permission
    sago::PermissionRequestResult result = permission_proxy.RequestPermission(
        sago::getDocumentsFolder(),
        sago::PermissionType::Read | sago::PermissionType::Write,
        sago::PermissionDuration::Session,
        "Need access to documents folder"
    );
    
    std::cout << "Permission request result: " << static_cast<int>(result.status) << std::endl;
    
    // Check permission
    sago::PermissionStatus status = permission_proxy.CheckPermission(
        sago::getDocumentsFolder(),
        sago::PermissionType::Read
    );
    
    std::cout << "Permission status: " << static_cast<int>(status) << std::endl;
    
    std::cout << "\n=== Example Complete ===\n";
    return 0;
}