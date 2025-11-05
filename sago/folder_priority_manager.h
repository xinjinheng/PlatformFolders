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

#ifndef SAGO_FOLDER_PRIORITY_MANAGER_H
#define SAGO_FOLDER_PRIORITY_MANAGER_H

#include <vector>
#include <string>
#include <map>
#include <memory>

namespace sago {

/**
 * Priority strategy for folder lookup
 */
enum class PriorityStrategy {
    Default,
    EnvironmentFirst,
    UserCustomFirst,
    PortableMode,
    RestrictedEnvironment
};

/**
 * Source of a folder path
 */
enum class PathSource {
    SystemDefault,
    EnvironmentVariable,
    UserCustom,
    ConfigFile
};

/**
 * Path entry with source information
 */
struct PathEntry {
    std::string path;
    PathSource source;
    int priority;
};

/**
 * Configuration for folder priority
 */
struct PriorityConfig {
    PriorityStrategy strategy = PriorityStrategy::Default;
    std::map<std::string, std::vector<PathEntry>> folder_paths;
    std::map<std::string, std::string> environment_overrides;
    int config_weight = 10;
};

/**
 * Manages folder path priorities and configuration
 */
class FolderPriorityManager {
public:
    FolderPriorityManager();
    ~FolderPriorityManager();
    
    /**
     * Load configuration from a file
     */
    bool LoadConfig(const std::string& filename);
    
    /**
     * Load multiple configuration files
     */
    bool LoadConfigs(const std::vector<std::string>& filenames);
    
    /**
     * Reload all configurations
     */
    bool ReloadConfigs();
    
    /**
     * Set the priority strategy
     */
    void SetStrategy(PriorityStrategy strategy);
    
    /**
     * Get the current priority strategy
     */
    PriorityStrategy GetStrategy() const;
    
    /**
     * Get the effective paths for a folder type with their sources
     */
    std::vector<PathEntry> GetEffectivePaths(const std::string& folder_type) const;
    
    /**
     * Get the highest priority path for a folder type
     */
    std::string GetHighestPriorityPath(const std::string& folder_type) const;
    
    /**
     * Add a custom path for a folder type
     */
    void AddCustomPath(const std::string& folder_type, const std::string& path, int priority = 50);
    
    /**
     * Clear all custom paths
     */
    void ClearCustomPaths();
    
    /**
     * Enable/disable portable mode
     */
    void SetPortableMode(bool enabled);
    
    /**
     * Check if portable mode is enabled
     */
    bool IsPortableMode() const;
    
private:
    struct Impl;
    std::unique_ptr<Impl> pImpl;
};

} // namespace sago

#endif // SAGO_FOLDER_PRIORITY_MANAGER_H