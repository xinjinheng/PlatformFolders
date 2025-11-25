/*
Its is under the MIT license, to encourage reuse by cut-and-paste.

The original files are hosted here: https://github.com/sago007/PlatformFolders

Copyright (c) 2015 Poul Sander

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

#ifndef SAGO_PLATFORM_FOLDERS_H
#define SAGO_PLATFORM_FOLDERS_H

#include <vector>
#include <string>
#include <stdexcept>
#include <string>

// 异常模式枚举
enum class PlatformFoldersExceptionMode {
    THROW,      // 默认，抛出异常
    RETURN_EMPTY, // 返回空字符串并记录日志
    CALLBACK    // 触发自定义错误回调
};

// 错误回调函数类型
typedef void (*PlatformFoldersErrorCallback)(const std::string& platform, int error_code, const std::string& function_name, const std::string& description);

// 设置错误回调函数
void setErrorLogger(PlatformFoldersErrorCallback callback);

// 设置异常模式
void setExceptionMode(PlatformFoldersExceptionMode mode);

// 基础异常类
class PlatformFoldersException : public std::exception {
public:
    PlatformFoldersException(const std::string& platform, int error_code, const std::string& function_name, const std::string& description);
    virtual ~PlatformFoldersException() noexcept override = default;
    virtual const char* what() const noexcept override;
    const std::string& getPlatform() const noexcept;
    int getErrorCode() const noexcept;
    const std::string& getFunctionName() const noexcept;
    const std::string& getDescription() const noexcept;

private:
    std::string platform_;
    int error_code_;
    std::string function_name_;
    std::string description_;
    mutable std::string what_;
};

// 空指针访问异常
class NullPtrAccessException : public PlatformFoldersException {
public:
    NullPtrAccessException(const std::string& platform, const std::string& function_name, const std::string& description);
};

// 系统调用失败异常
class SystemCallFailedException : public PlatformFoldersException {
public:
    SystemCallFailedException(const std::string& platform, int error_code, const std::string& function_name, const std::string& description);
};

// 环境变量无效异常
class EnvVarInvalidException : public PlatformFoldersException {
public:
    EnvVarInvalidException(const std::string& platform, const std::string& function_name, const std::string& description);
};

// 路径验证失败异常
class PathValidationException : public PlatformFoldersException {
public:
    PathValidationException(const std::string& platform, const std::string& function_name, const std::string& description);
};

// 越界访问异常
class OutOfRangeException : public PlatformFoldersException {
public:
    OutOfRangeException(const std::string& platform, const std::string& function_name, const std::string& description);
};

/**
 * The namespace I use for common function. Nothing special about it.
 */
namespace sago {

// 全局异常模式
extern PlatformFoldersExceptionMode g_exception_mode;

// 全局错误回调
extern PlatformFoldersErrorCallback g_error_callback;

// 记录错误日志
void logError(const std::string& platform, int error_code, const std::string& function_name, const std::string& description);

// 处理错误，根据当前异常模式决定抛出异常、返回空字符串或触发回调
bool handleError(const std::string& platform, int error_code, const std::string& function_name, const std::string& description);

// 检查空指针
void checkNullPtr(const void* ptr, const std::string& platform, const std::string& function_name, const std::string& description);

// 检查路径有效性
void checkPathValidity(const std::string& path, const std::string& platform, const std::string& function_name, const std::string& description);

// 检查容器越界
void checkContainerBounds(size_t index, size_t size, const std::string& platform, const std::string& function_name, const std::string& description);

#ifndef DOXYGEN_SHOULD_SKIP_THIS
namespace internal {
#if !defined(_WIN32) && !defined(__APPLE__)
void appendExtraFoldersTokenizer(const char* envName, const char* envValue, std::vector<std::string>& folders);
#endif
#ifdef _WIN32
std::string win32_utf16_to_utf8(const wchar_t* wstr);
std::wstring win32_utf8_to_utf16(const char* str);
#endif

namespace internal {
/**
 * Checks if a directory exists and creates it if it doesn't.
 * @param path The path to the directory to check/create.
 * @return True if the directory exists or was successfully created, false otherwise.
 */
bool createDirectoryIfNotExists(const std::string& path);
}
#ifndef _WIN32
std::string getHome();
#endif
}
#endif  //DOXYGEN_SHOULD_SKIP_THIS

/**
 * Retrives the base folder for storing data files.
 * You must add the program name yourself like this:
 * @code{.cpp}
 * string data_home = getDataHome()+"/My Program Name/";
 * @endcode
 * On Windows this defaults to %APPDATA% (Roaming profile)
 * On Linux this defaults to ~/.local/share but can be configured by the user
 * @return The base folder for storing program data.
 */
std::string getDataHome();

/**
 * Retrives the base folder for storing config files.
 * You must add the program name yourself like this:
 * @code{.cpp}
 * string data_home = getConfigHome()+"/My Program Name/";
 * @endcode
 * On Windows this defaults to %APPDATA% (Roaming profile)
 * On Linux this defaults to ~/.config but can be configured by the user
 * @return The base folder for storing config data.
 */
std::string getConfigHome();

/**
 * Retrives the base folder for storing cache files.
 * You must add the program name yourself like this:
 * @code{.cpp}
 * string data_home = getCacheDir()+"/My Program Name/cache/";
 * @endcode
 * On Windows this defaults to %APPDATALOCAL%
 * On Linux this defaults to ~/.cache but can be configured by the user
 * Note that it is recommended to append "cache" after the program name to prevent conflicting with "StateDir" under Windows
 * @return The base folder for storing data that do not need to be backed up and might be deleted.
 */
std::string getCacheDir();

/**
 * Retrives the base folder used for state files.
 * You must add the program name yourself like this:
 * @code{.cpp}
 * string data_home = getStateDir()+"/My Program Name/";
 * @endcode
 * On Windows this defaults to %APPDATALOCAL%
 * On Linux this defaults to ~/.local/state but can be configured by the user
 * On OS X this is the same as getDataHome()
 * @return The base folder for storing data that do not need to be backed up but should not be reguarly deleted either.
 */
std::string getStateDir();

/**
 * This will append extra folders that your program should be looking for data files in.
 * This does not normally include the path returned by GetDataHome().
 * If you want all the folders you should do something like:
 * @code{.cpp}
 * vector<string> folders;
 * folders.push_back(getDataHome());
 * appendAdditionalDataDirectories(folders);
 * for (string s& : folders) {
 *     s+="/My Program Name/";
 * }
 * @endcode
 * You must apply "/My Program Name/" to all the strings.
 * The string at the lowest index has the highest priority.
 * @param homes A vector that extra folders will be appended to.
 */
void appendAdditionalDataDirectories(std::vector<std::string>& homes);

/**
 * This will append extra folders that your program should be looking for config files in.
 * This does not normally include the path returned by GetConfigHome().
 * If you want all the folders you should do something like:
 * @code{.cpp}
 * std::vector<std::string> folders;
 * folders.push_back(sago::getConfigHome());
 * sago::appendAdditionalConfigDirectories(folders);
 * for (std::string s& : folders) {
 *     s+="/My Program Name/";
 * }
 * @endcode
 * You must apply "/My Program Name/" to all the strings.
 * The string at the lowest index has the highest priority.
 * @param homes A vector that extra folders will be appended to.
 */
void appendAdditionalConfigDirectories(std::vector<std::string>& homes);

/**
 * The folder that represents the desktop.
 * Normally you should try not to use this folder.
 * @return Absolute path to the user's desktop
 */
std::string getDesktopFolder();

/**
 * The folder to store user documents to
 * @return Absolute path to the "Documents" folder
 */
std::string getDocumentsFolder();

/**
 * The folder where files are downloaded.
 * @return Absolute path to the folder where files are downloaded to.
 */
std::string getDownloadFolder();

/**
 * The folder where files are downloaded.
 * @note This is provided for backward compatibility. Use getDownloadFolder instead.
 * @return Absolute path to the folder where files are downloaded to.
 */
std::string getDownloadFolder1();

/**
 * The folder for storing the user's pictures.
 * @return Absolute path to the "Picture" folder
 */
std::string getPicturesFolder();

/**
 * This returns the folder that can be used for sharing files with other users on the same system.
 * @return Absolute path to the "Public" folder
 */
std::string getPublicFolder();

/**
 * The folder where music is stored
 * @return Absolute path to the music folder
 */
std::string getMusicFolder();

/**
 * The folder where video is stored
 * @return Absolute path to the video folder
 */
std::string getVideoFolder();

/**
 * A base folder for storing saved games.
 * You must add the program name to it like this:
 * @code{.cpp}
 * string saved_games_folder = sago::getSaveGamesFolder1()+"/My Program Name/";
 * @endcode
 * @note Windows: This is an XP compatible version and returns the path to "My Games" in Documents. Vista and later has an official folder.
 * @note Linux: XDF does not define a folder for saved games. This will just return the same as GetDataHome()
 * @return The folder base folder for storing save games.
 */
std::string getSaveGamesFolder1();

/**
 * A base folder for storing saved games.
 * You must add the program name to it like this:
 * @code{.cpp}
 * string saved_games_folder = sago::getSaveGamesFolder2()+"/My Program Name/";
 * @endcode
 * @note PlatformFolders provide different folders to for saved games as not all operating systems has support for Saved Games yet.
 * It is recommended to pick the highest number (currently getSaveGamesFolder2) at the time your product enters production and stick with it
 * @note Windows: This returns the "Saved Games" folder. This folder exist in Vista and later
 * @note Linux: XDF does not define a folder for saved games. This will just return the same as GetDataHome()
 * @return The folder base folder for storing save games.
 */
std::string getSaveGamesFolder2();

#ifndef DOXYGEN_SHOULD_SKIP_THIS

/**
 * This class contains methods for finding the system depended special folders.
 * For Windows these folders are either by convention or given by CSIDL.
 * For Linux XDG convention is used.
 * The Linux version has very little error checking and assumes that the config is correct
 */
class PlatformFolders {
public:
	PlatformFolders();
	~PlatformFolders();
	/**
	 * The folder that represents the desktop.
	 * Normally you should try not to use this folder.
	 * @return Absolute path to the user's desktop
	 */
	std::string getDesktopFolder() const;
	/**
	 * The folder to store user documents to
	 * @return Absolute path to the "Documents" folder
	 */
	std::string getDocumentsFolder() const;
	/**
	 * The folder for storing the user's pictures.
	 * @return Absolute path to the "Picture" folder
	 */
	std::string getPicturesFolder() const;
	/**
	 * Use sago::getPublicFolder() instead!
	 */
	std::string getPublicFolder() const;
	/**
	 * The folder where files are downloaded.
	 * @note Windows: This version is XP compatible and returns the Desktop. Vista and later has a dedicated folder.
	 * @return Absolute path to the folder where files are downloaded to.
	 */
	std::string getDownloadFolder1() const;
	/**
	 * The folder where music is stored
	 * @return Absolute path to the music folder
	 */
	std::string getMusicFolder() const;
	/**
	 * The folder where video is stored
	 * @return Absolute path to the video folder
	 */
	std::string getVideoFolder() const;
	/**
	 * The base folder for storing saved games.
	 * You must add the program name to it like this:
	 * @code{.cpp}
	 * PlatformFolders pf;
	 * string saved_games_folder = pf.getSaveGamesFolder1()+"/My Program Name/";
	 * @endcode
	 * @note Windows: This is an XP compatible version and returns the path to "My Games" in Documents. Vista and later has an official folder.
	 * @note Linux: XDF does not define a folder for saved games. This will just return the same as GetDataHome()
	 * @return The folder base folder for storing save games.
	 */
	std::string getSaveGamesFolder1() const;
private:
	PlatformFolders(const PlatformFolders&) = delete;
	PlatformFolders& operator=(const PlatformFolders&) = delete;
#if !defined(_WIN32) && !defined(__APPLE__)
	struct PlatformFoldersData;
	PlatformFoldersData* data;
#endif
};

#endif // skip doxygen


}  //namespace sago

#endif  /* PLATFORM_FOLDERS_H */
