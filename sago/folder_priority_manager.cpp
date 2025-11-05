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

#include "folder_priority_manager.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <stdexcept>

namespace sago {

struct FolderPriorityManager::Impl {
    PriorityStrategy strategy = PriorityStrategy::Default;
    bool portable_mode = false;
    std::vector<std::string> loaded_configs;
    std::map<std::string, std::vector<PathEntry>> merged_paths;
    
    // Merge path entries from multiple configurations
    void MergePaths(const std::vector<PathEntry>& new_entries, const std::string& folder_type, int weight) {
        auto& entries = merged_paths[folder_type];
        
        // Add or update entries
        for (const auto& new_entry : new_entries) {
            auto it = std::find_if(entries.begin(), entries.end(), 
                [&new_entry](const PathEntry& e) {
                    return e.path == new_entry.path && e.source == new_entry.source;
                });
            
            if (it != entries.end()) {
                // Update if new weight is higher
                if (weight > it->priority) {
                    it->priority = weight;
                }
            } else {
                // Add new entry with weight
                PathEntry entry = new_entry;
                entry.priority = weight;
                entries.push_back(entry);
            }
        }
        
        // Sort entries by priority (descending)
        std::sort(entries.begin(), entries.end(), 
            [](const PathEntry& a, const PathEntry& b) {
                return a.priority > b.priority;
            });
    }
    
    // Apply priority strategy to filter and reorder paths
    std::vector<PathEntry> ApplyStrategy(const std::vector<PathEntry>& entries) const {
        std::vector<PathEntry> result = entries;
        
        switch (strategy) {
            case PriorityStrategy::EnvironmentFirst:
                // Reorder to put environment variables first
                std::sort(result.begin(), result.end(), 
                    [](const PathEntry& a, const PathEntry& b) {
                        if (a.source == PathSource::EnvironmentVariable && b.source != PathSource::EnvironmentVariable) {
                            return true;
                        }
                        if (a.source != PathSource::EnvironmentVariable && b.source == PathSource::EnvironmentVariable) {
                            return false;
                        }
                        return a.priority > b.priority;
                    });
                break;
                
            case PriorityStrategy::UserCustomFirst:
                // Reorder to put user custom paths first
                std::sort(result.begin(), result.end(), 
                    [](const PathEntry& a, const PathEntry& b) {
                        if (a.source == PathSource::UserCustom && b.source != PathSource::UserCustom) {
                            return true;
                        }
                        if (a.source != PathSource::UserCustom && b.source == PathSource::UserCustom) {
                            return false;
                        }
                        return a.priority > b.priority;
                    });
                break;
                
            case PriorityStrategy::PortableMode:
                // Only user custom paths in portable mode
                result.erase(std::remove_if(result.begin(), result.end(), 
                    [](const PathEntry& e) {
                        return e.source != PathSource::UserCustom;
                    }), result.end());
                break;
                
            case PriorityStrategy::RestrictedEnvironment:
                // Only system default paths in restricted mode
                result.erase(std::remove_if(result.begin(), result.end(), 
                    [](const PathEntry& e) {
                        return e.source != PathSource::SystemDefault;
                    }), result.end());
                break;
                
            case PriorityStrategy::Default:
            default:
                // Already sorted by priority
                break;
        }
        
        return result;
    }
};

FolderPriorityManager::FolderPriorityManager() : pImpl(std::make_unique<Impl>()) {
}

FolderPriorityManager::~FolderPriorityManager() {
}

bool FolderPriorityManager::LoadConfig(const std::string& filename) {
    try {
        std::ifstream file(filename);
        if (!file.is_open()) {
            return false;
        }
        
        std::string line;
        std::string current_section;
        PriorityConfig config;
        
        while (std::getline(file, line)) {
            // Trim whitespace
            line.erase(line.begin(), std::find_if(line.begin(), line.end(), [](unsigned char ch) {
                return !std::isspace(ch);
            }));
            line.erase(std::find_if(line.rbegin(), line.rend(), [](unsigned char ch) {
                return !std::isspace(ch);
            }).base(), line.end());
            
            // Skip empty lines and comments
            if (line.empty() || line[0] == '#') {
                continue;
            }
            
            // Check for section header
            if (line[0] == '[' && line.back() == ']') {
                current_section = line.substr(1, line.size() - 2);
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
            
            // Process based on section
            if (current_section == "General") {
                if (key == "strategy") {
                    if (value == "environment_first") {
                        config.strategy = PriorityStrategy::EnvironmentFirst;
                    } else if (value == "user_custom_first") {
                        config.strategy = PriorityStrategy::UserCustomFirst;
                    } else if (value == "portable_mode") {
                        config.strategy = PriorityStrategy::PortableMode;
                    } else if (value == "restricted_environment") {
                        config.strategy = PriorityStrategy::RestrictedEnvironment;
                    } else {
                        config.strategy = PriorityStrategy::Default;
                    }
                } else if (key == "config_weight") {
                    config.config_weight = std::stoi(value);
                }
            } else if (current_section == "EnvironmentOverrides") {
                config.environment_overrides[key] = value;
            } else if (current_section.substr(0, 6) == "Folder_") {
                std::string folder_type = current_section.substr(6);
                PathEntry entry;
                entry.path = value;
                entry.source = PathSource::ConfigFile;
                entry.priority = config.config_weight;
                config.folder_paths[folder_type].push_back(entry);
            }
        }
        
        // Merge the loaded config
        for (const auto& pair : config.folder_paths) {
            pImpl->MergePaths(pair.second, pair.first, config.config_weight);
        }
        
        // Update strategy if it's not default
        if (config.strategy != PriorityStrategy::Default) {
            pImpl->strategy = config.strategy;
        }
        
        // Add to loaded configs
        pImpl->loaded_configs.push_back(filename);
        
        return true;
    } catch (const std::exception& e) {
        return false;
    }
}

bool FolderPriorityManager::LoadConfigs(const std::vector<std::string>& filenames) {
    bool all_loaded = true;
    for (const auto& filename : filenames) {
        if (!LoadConfig(filename)) {
            all_loaded = false;
        }
    }
    return all_loaded;
}

bool FolderPriorityManager::ReloadConfigs() {
    // Clear existing merged paths
    pImpl->merged_paths.clear();
    
    // Reload all configs
    std::vector<std::string> configs_to_reload = pImpl->loaded_configs;
    pImpl->loaded_configs.clear();
    
    return LoadConfigs(configs_to_reload);
}

void FolderPriorityManager::SetStrategy(PriorityStrategy strategy) {
    pImpl->strategy = strategy;
    if (strategy == PriorityStrategy::PortableMode) {
        pImpl->portable_mode = true;
    } else {
        pImpl->portable_mode = false;
    }
}

PriorityStrategy FolderPriorityManager::GetStrategy() const {
    return pImpl->strategy;
}

std::vector<PathEntry> FolderPriorityManager::GetEffectivePaths(const std::string& folder_type) const {
    auto it = pImpl->merged_paths.find(folder_type);
    if (it == pImpl->merged_paths.end()) {
        return {};
    }
    
    return pImpl->ApplyStrategy(it->second);
}

std::string FolderPriorityManager::GetHighestPriorityPath(const std::string& folder_type) const {
    auto paths = GetEffectivePaths(folder_type);
    if (!paths.empty()) {
        return paths[0].path;
    }
    return "";
}

void FolderPriorityManager::AddCustomPath(const std::string& folder_type, const std::string& path, int priority) {
    PathEntry entry;
    entry.path = path;
    entry.source = PathSource::UserCustom;
    entry.priority = priority;
    
    pImpl->MergePaths({entry}, folder_type, priority);
}

void FolderPriorityManager::ClearCustomPaths() {
    for (auto& pair : pImpl->merged_paths) {
        auto& entries = pair.second;
        entries.erase(std::remove_if(entries.begin(), entries.end(), 
            [](const PathEntry& e) {
                return e.source == PathSource::UserCustom;
            }), entries.end());
    }
}

void FolderPriorityManager::SetPortableMode(bool enabled) {
    pImpl->portable_mode = enabled;
    if (enabled) {
        pImpl->strategy = PriorityStrategy::PortableMode;
    } else {
        pImpl->strategy = PriorityStrategy::Default;
    }
}

bool FolderPriorityManager::IsPortableMode() const {
    return pImpl->portable_mode;
}

} // namespace sago