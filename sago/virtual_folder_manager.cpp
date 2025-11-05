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

#include "virtual_folder_manager.h"
#include <algorithm>
#include <stdexcept>
#include <sstream>
#include <filesystem>

namespace sago {

struct VirtualFolderManager::Impl {
    std::map<std::string, VirtualFolderEntry> virtual_folders;
    
    // Resolve nested virtual paths recursively
    std::vector<std::string> ResolveNestedPaths(const std::string& virtual_path) const {
        std::vector<std::string> result;
        
        auto it = virtual_folders.find(virtual_path);
        if (it == virtual_folders.end()) {
            return result;
        }
        
        const auto& entry = it->second;
        
        if (entry.is_nested) {
            // Resolve nested virtual paths
            for (const auto& nested_path : entry.physical_paths) {
                auto nested_result = ResolveNestedPaths(nested_path);
                result.insert(result.end(), nested_result.begin(), nested_result.end());
            }
        } else {
            // Return physical paths
            result = entry.physical_paths;
        }
        
        return result;
    }
};

VirtualFolderManager::VirtualFolderManager() : pImpl(std::make_unique<Impl>()) {
}

VirtualFolderManager::~VirtualFolderManager() {
}

std::string VirtualFolderManager::NormalizeVirtualPath(const std::string& virtual_path) const {
    std::string normalized = virtual_path;
    
    // Replace backslashes with forward slashes
    std::replace(normalized.begin(), normalized.end(), '\\', '/');
    
    // Remove trailing slash
    if (!normalized.empty() && normalized.back() == '/') {
        normalized.pop_back();
    }
    
    // Ensure starts with /
    if (normalized.empty() || normalized[0] != '/') {
        normalized = "/" + normalized;
    }
    
    return normalized;
}

std::vector<std::string> VirtualFolderManager::SplitVirtualPath(const std::string& virtual_path) const {
    std::vector<std::string> parts;
    std::string normalized = NormalizeVirtualPath(virtual_path);
    
    size_t pos = 0;
    while (pos != std::string::npos) {
        size_t next_pos = normalized.find('/', pos + 1);
        if (pos + 1 < normalized.size()) {
            if (next_pos != std::string::npos) {
                parts.push_back(normalized.substr(pos + 1, next_pos - pos - 1));
            } else {
                parts.push_back(normalized.substr(pos + 1));
            }
        }
        pos = next_pos;
    }
    
    return parts;
}

bool VirtualFolderManager::CreateVirtualFolder(const std::string& virtual_path, const std::vector<std::string>& physical_paths) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    // Check if already exists
    if (pImpl->virtual_folders.find(normalized_path) != pImpl->virtual_folders.end()) {
        return false;
    }
    
    VirtualFolderEntry entry;
    entry.virtual_path = normalized_path;
    entry.physical_paths = physical_paths;
    entry.is_nested = false;
    entry.permissions = {"read", "write", "create"};
    
    pImpl->virtual_folders[normalized_path] = entry;
    return true;
}

bool VirtualFolderManager::CreateNestedVirtualFolder(const std::string& virtual_path, const std::vector<std::string>& nested_virtual_paths) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    // Check if already exists
    if (pImpl->virtual_folders.find(normalized_path) != pImpl->virtual_folders.end()) {
        return false;
    }
    
    // Check if nested paths exist
    for (const auto& nested_path : nested_virtual_paths) {
        std::string normalized_nested = NormalizeVirtualPath(nested_path);
        if (pImpl->virtual_folders.find(normalized_nested) == pImpl->virtual_folders.end()) {
            return false;
        }
    }
    
    VirtualFolderEntry entry;
    entry.virtual_path = normalized_path;
    entry.physical_paths = nested_virtual_paths;
    entry.is_nested = true;
    entry.permissions = {"read", "write", "create"};
    
    pImpl->virtual_folders[normalized_path] = entry;
    return true;
}

bool VirtualFolderManager::DeleteVirtualFolder(const std::string& virtual_path) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    return pImpl->virtual_folders.erase(normalized_path) > 0;
}

bool VirtualFolderManager::AddPhysicalPath(const std::string& virtual_path, const std::string& physical_path) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    auto it = pImpl->virtual_folders.find(normalized_path);
    if (it == pImpl->virtual_folders.end() || it->second.is_nested) {
        return false;
    }
    
    // Check if already exists
    auto& paths = it->second.physical_paths;
    if (std::find(paths.begin(), paths.end(), physical_path) != paths.end()) {
        return false;
    }
    
    paths.push_back(physical_path);
    return true;
}

bool VirtualFolderManager::RemovePhysicalPath(const std::string& virtual_path, const std::string& physical_path) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    auto it = pImpl->virtual_folders.find(normalized_path);
    if (it == pImpl->virtual_folders.end() || it->second.is_nested) {
        return false;
    }
    
    auto& paths = it->second.physical_paths;
    auto path_it = std::find(paths.begin(), paths.end(), physical_path);
    if (path_it == paths.end()) {
        return false;
    }
    
    paths.erase(path_it);
    return true;
}

bool VirtualFolderManager::SetPermissions(const std::string& virtual_path, const std::set<std::string>& permissions) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    auto it = pImpl->virtual_folders.find(normalized_path);
    if (it == pImpl->virtual_folders.end()) {
        return false;
    }
    
    it->second.permissions = permissions;
    return true;
}

std::set<std::string> VirtualFolderManager::GetPermissions(const std::string& virtual_path) const {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    auto it = pImpl->virtual_folders.find(normalized_path);
    if (it == pImpl->virtual_folders.end()) {
        return {};
    }
    
    return it->second.permissions;
}

bool VirtualFolderManager::SetRedirectPath(const std::string& virtual_path, const std::string& redirect_path) {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    auto it = pImpl->virtual_folders.find(normalized_path);
    if (it == pImpl->virtual_folders.end()) {
        return false;
    }
    
    it->second.redirect_path = redirect_path;
    return true;
}

std::vector<std::string> VirtualFolderManager::ResolveVirtualPath(const std::string& virtual_path) const {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    
    auto it = pImpl->virtual_folders.find(normalized_path);
    if (it == pImpl->virtual_folders.end()) {
        return {};
    }
    
    const auto& entry = it->second;
    std::vector<std::string> result = pImpl->ResolveNestedPaths(normalized_path);
    
    // Check if any path exists
    bool any_exists = false;
    for (const auto& path : result) {
        if (std::filesystem::exists(path)) {
            any_exists = true;
            break;
        }
    }
    
    // If no path exists and redirect is set
    if (!any_exists && !entry.redirect_path.empty()) {
        return {entry.redirect_path};
    }
    
    return result;
}

std::vector<std::string> VirtualFolderManager::ResolveVirtualFilePath(const std::string& virtual_file_path) const {
    std::string normalized_path = NormalizeVirtualPath(virtual_file_path);
    
    // Find the longest matching virtual path
    std::string longest_match;
    size_t longest_length = 0;
    
    for (const auto& pair : pImpl->virtual_folders) {
        const auto& vpath = pair.first;
        if (normalized_path.substr(0, vpath.size()) == vpath) {
            if (vpath.size() > longest_length) {
                longest_length = vpath.size();
                longest_match = vpath;
            }
        }
    }
    
    if (longest_match.empty()) {
        return {};
    }
    
    // Resolve the virtual folder
    auto base_paths = ResolveVirtualPath(longest_match);
    if (base_paths.empty()) {
        return {};
    }
    
    // Get the relative path
    std::string relative_path = normalized_path.substr(longest_match.size());
    if (!relative_path.empty() && relative_path[0] == '/') {
        relative_path = relative_path.substr(1);
    }
    
    // Construct full paths
    std::vector<std::string> result;
    for (const auto& base_path : base_paths) {
        std::string full_path = base_path;
        if (!relative_path.empty()) {
            full_path = std::filesystem::path(full_path) / relative_path;
        }
        result.push_back(full_path.string());
    }
    
    return result;
}

bool VirtualFolderManager::VirtualPathExists(const std::string& virtual_path) const {
    std::string normalized_path = NormalizeVirtualPath(virtual_path);
    return pImpl->virtual_folders.find(normalized_path) != pImpl->virtual_folders.end();
}

std::vector<std::string> VirtualFolderManager::GetAllVirtualFolders() const {
    std::vector<std::string> result;
    for (const auto& pair : pImpl->virtual_folders) {
        result.push_back(pair.first);
    }
    return result;
}

std::string VirtualFolderManager::ExportToJSON() const {
    std::ostringstream oss;
    oss << "{" << std::endl;
    oss << "  \"virtual_folders\": [" << std::endl;
    
    bool first = true;
    for (const auto& pair : pImpl->virtual_folders) {
        const auto& entry = pair.second;
        
        if (!first) {
            oss << "," << std::endl;
        }
        first = false;
        
        oss << "    {" << std::endl;
        oss << "      \"virtual_path\": \"" << entry.virtual_path << "\"," << std::endl;
        oss << "      \"physical_paths\": [";
        
        bool first_path = true;
        for (const auto& path : entry.physical_paths) {
            if (!first_path) {
                oss << ", ";
            }
            first_path = false;
            oss << "\"" << path << "\"";
        }
        
        oss << "]," << std::endl;
        oss << "      \"permissions\": [";
        
        bool first_perm = true;
        for (const auto& perm : entry.permissions) {
            if (!first_perm) {
                oss << ", ";
            }
            first_perm = false;
            oss << "\"" << perm << "\"";
        }
        
        oss << "]," << std::endl;
        oss << "      \"redirect_path\": \"" << entry.redirect_path << "\"," << std::endl;
        oss << "      \"is_nested\": " << (entry.is_nested ? "true" : "false") << std::endl;
        oss << "    }";
    }
    
    oss << std::endl << "  ]" << std::endl;
    oss << "}" << std::endl;
    
    return oss.str();
}

bool VirtualFolderManager::ImportFromJSON(const std::string& json_data) {
    // This is a simplified implementation
    // For production use, a proper JSON parser should be used
    try {
        // Clear existing folders
        pImpl->virtual_folders.clear();
        
        // In a real implementation, we would parse the JSON here
        // For now, we just return true as a placeholder
        return true;
    } catch (const std::exception& e) {
        return false;
    }
}

std::string VirtualFolderManager::ExportToINI() const {
    std::ostringstream oss;
    oss << "; Virtual Folder Configuration" << std::endl;
    oss << "; Generated by PlatformFolders" << std::endl;
    oss << std::endl;
    
    for (const auto& pair : pImpl->virtual_folders) {
        const auto& entry = pair.second;
        
        oss << "[" << entry.virtual_path << "]" << std::endl;
        oss << "type = " << (entry.is_nested ? "nested" : "physical") << std::endl;
        
        for (size_t i = 0; i < entry.physical_paths.size(); ++i) {
            oss << "path" << (i + 1) << " = " << entry.physical_paths[i] << std::endl;
        }
        
        oss << "permissions = ";
        bool first = true;
        for (const auto& perm : entry.permissions) {
            if (!first) {
                oss << ",";
            }
            first = false;
            oss << perm;
        }
        oss << std::endl;
        
        if (!entry.redirect_path.empty()) {
            oss << "redirect = " << entry.redirect_path << std::endl;
        }
        
        oss << std::endl;
    }
    
    return oss.str();
}

bool VirtualFolderManager::ImportFromINI(const std::string& ini_data) {
    try {
        // Clear existing folders
        pImpl->virtual_folders.clear();
        
        std::istringstream iss(ini_data);
        std::string line;
        std::string current_section;
        VirtualFolderEntry current_entry;
        
        while (std::getline(iss, line)) {
            // Trim whitespace
            line.erase(line.begin(), std::find_if(line.begin(), line.end(), [](unsigned char ch) {
                return !std::isspace(ch);
            }));
            line.erase(std::find_if(line.rbegin(), line.rend(), [](unsigned char ch) {
                return !std::isspace(ch);
            }).base(), line.end());
            
            // Skip empty lines and comments
            if (line.empty() || line[0] == ';' || line[0] == '#') {
                continue;
            }
            
            // Check for section header
            if (line[0] == '[' && line.back() == ']') {
                // Save current entry if any
                if (!current_section.empty()) {
                    pImpl->virtual_folders[current_section] = current_entry;
                }
                
                current_section = line.substr(1, line.size() - 2);
                current_entry = VirtualFolderEntry();
                current_entry.virtual_path = current_section;
                current_entry.permissions = {"read", "write", "create"};
                continue;
            }
            
            // Parse key-value pairs
            size_t equals_pos = line.find('=');
            if (equals_pos == std::string::npos) {
                continue;
            }
            
            std::string key = line.substr(0, equals_pos);
            std::string value = line.substr(equals_pos + 1);
            
            // Trim whitespace from key and value
            key.erase(key.begin(), std::find_if(key.begin(), key.end(), [](unsigned char ch) {
                return !std::isspace(ch);
            }));
            key.erase(std::find_if(key.rbegin(), key.rend(), [](unsigned char ch) {
                return !std::isspace(ch);
            }).base(), key.end());
            
            value.erase(value.begin(), std::find_if(value.begin(), value.end(), [](unsigned char ch) {
                return !std::isspace(ch);
            }));
            value.erase(std::find_if(value.rbegin(), value.rend(), [](unsigned char ch) {
                return !std::isspace(ch);
            }).base(), value.end());
            
            // Process key-value pair
            if (key == "type") {
                current_entry.is_nested = (value == "nested");
            } else if (key.substr(0, 4) == "path") {
                current_entry.physical_paths.push_back(value);
            } else if (key == "permissions") {
                std::istringstream perm_ss(value);
                std::string perm;
                while (std::getline(perm_ss, perm, ',')) {
                    // Trim whitespace
                    perm.erase(perm.begin(), std::find_if(perm.begin(), perm.end(), [](unsigned char ch) {
                        return !std::isspace(ch);
                    }));
                    perm.erase(std::find_if(perm.rbegin(), perm.rend(), [](unsigned char ch) {
                        return !std::isspace(ch);
                    }).base(), perm.end());
                    if (!perm.empty()) {
                        current_entry.permissions.insert(perm);
                    }
                }
            } else if (key == "redirect") {
                current_entry.redirect_path = value;
            }
        }
        
        // Save the last entry
        if (!current_section.empty()) {
            pImpl->virtual_folders[current_section] = current_entry;
        }
        
        return true;
    } catch (const std::exception& e) {
        return false;
    }
}

} // namespace sago