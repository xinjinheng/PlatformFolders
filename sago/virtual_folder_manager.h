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

#ifndef SAGO_VIRTUAL_FOLDER_MANAGER_H
#define SAGO_VIRTUAL_FOLDER_MANAGER_H

#include <vector>
#include <string>
#include <map>
#include <memory>
#include <set>

namespace sago {

/**
 * Virtual folder entry
 */
struct VirtualFolderEntry {
    std::string virtual_path;
    std::vector<std::string> physical_paths;
    std::set<std::string> permissions;
    std::string redirect_path;
    bool is_nested = false;
};

/**
 * Virtual folder manager
 */
class VirtualFolderManager {
public:
    VirtualFolderManager();
    ~VirtualFolderManager();
    
    /**
     * Create a virtual folder
     */
    bool CreateVirtualFolder(const std::string& virtual_path, const std::vector<std::string>& physical_paths);
    
    /**
     * Create a nested virtual folder
     */
    bool CreateNestedVirtualFolder(const std::string& virtual_path, const std::vector<std::string>& nested_virtual_paths);
    
    /**
     * Delete a virtual folder
     */
    bool DeleteVirtualFolder(const std::string& virtual_path);
    
    /**
     * Add a physical path to a virtual folder
     */
    bool AddPhysicalPath(const std::string& virtual_path, const std::string& physical_path);
    
    /**
     * Remove a physical path from a virtual folder
     */
    bool RemovePhysicalPath(const std::string& virtual_path, const std::string& physical_path);
    
    /**
     * Set permissions for a virtual folder
     */
    bool SetPermissions(const std::string& virtual_path, const std::set<std::string>& permissions);
    
    /**
     * Get permissions for a virtual folder
     */
    std::set<std::string> GetPermissions(const std::string& virtual_path) const;
    
    /**
     * Set redirect path for a virtual folder
     */
    bool SetRedirectPath(const std::string& virtual_path, const std::string& redirect_path);
    
    /**
     * Resolve a virtual path to physical paths
     */
    std::vector<std::string> ResolveVirtualPath(const std::string& virtual_path) const;
    
    /**
     * Resolve a virtual file path to physical file paths
     */
    std::vector<std::string> ResolveVirtualFilePath(const std::string& virtual_file_path) const;
    
    /**
     * Check if a virtual path exists
     */
    bool VirtualPathExists(const std::string& virtual_path) const;
    
    /**
     * Get all virtual folders
     */
    std::vector<std::string> GetAllVirtualFolders() const;
    
    /**
     * Export virtual folder configuration to JSON
     */
    std::string ExportToJSON() const;
    
    /**
     * Import virtual folder configuration from JSON
     */
    bool ImportFromJSON(const std::string& json_data);
    
    /**
     * Export virtual folder configuration to INI
     */
    std::string ExportToINI() const;
    
    /**
     * Import virtual folder configuration from INI
     */
    bool ImportFromINI(const std::string& ini_data);
    
private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
    
    // Helper functions
    std::string NormalizeVirtualPath(const std::string& virtual_path) const;
    std::vector<std::string> SplitVirtualPath(const std::string& virtual_path) const;
};

} // namespace sago

#endif // SAGO_VIRTUAL_FOLDER_MANAGER_H