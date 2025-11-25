/*
Its is under the MIT license, to encourage reuse by cut-and-paste.

The original files are hosted here: https://github.com/sago007/PlatformFolders

Copyright (c) 2015-2016 Poul Sander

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

#include "platform_folders.h"
#include <iostream>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>

#ifndef _WIN32

#include <pwd.h>
#include <unistd.h>

namespace sago {

// 全局异常模式
PlatformFoldersExceptionMode g_exception_mode = PlatformFoldersExceptionMode::kExceptionMode;

// 全局错误回调
PlatformFoldersErrorCallback g_error_callback = nullptr;

// 记录错误日志
void logError(const std::string& platform, int error_code, const std::string& function_name, const std::string& description) {
	std::cerr << "PlatformFolders Error [" << platform << "]: " << function_name << " failed with code " << error_code << ": " << description << std::endl;
}

// 处理错误，根据当前异常模式决定抛出异常、返回空字符串或触发回调
bool handleError(const std::string& platform, int error_code, const std::string& function_name, const std::string& description) {
	logError(platform, error_code, function_name, description);

	if (g_error_callback != nullptr) {
		g_error_callback(platform, error_code, function_name, description);
	}

	if (g_exception_mode == PlatformFoldersExceptionMode::kExceptionMode) {
		throw PlatformFoldersSystemCallException(platform, error_code, function_name, description);
	}

	// 在容错模式下返回false表示错误
	return false;
}

// 检查空指针
void checkNullPtr(const void* ptr, const std::string& platform, const std::string& function_name, const std::string& description) {
	if (ptr == nullptr) {
		logError(platform, -1, function_name, description);

		if (g_error_callback != nullptr) {
			g_error_callback(platform, -1, function_name, description);
		}

		if (g_exception_mode == PlatformFoldersExceptionMode::kExceptionMode) {
			throw PlatformFoldersNullPointerException(platform, function_name, description);
		}
	}
}

// 检查路径有效性
void checkPathValidity(const std::string& path, const std::string& platform, const std::string& function_name, const std::string& description) {
	if (path.empty()) {
		logError(platform, -2, function_name, description);

		if (g_error_callback != nullptr) {
			g_error_callback(platform, -2, function_name, description);
		}

		if (g_exception_mode == PlatformFoldersExceptionMode::kExceptionMode) {
			throw PlatformFoldersInvalidPathException(platform, function_name, description);
		}
	}
}

// 检查容器越界
void checkContainerBounds(size_t index, size_t size, const std::string& platform, const std::string& function_name, const std::string& description) {
	if (index >= size) {
		logError(platform, -3, function_name, description);

		if (g_error_callback != nullptr) {
			g_error_callback(platform, -3, function_name, description);
		}

		if (g_exception_mode == PlatformFoldersExceptionMode::kExceptionMode) {
			throw PlatformFoldersContainerBoundsException(platform, function_name, description);
		}
	}
}

namespace internal {

/**
 * Retrives the effective user's home dir.
 * If the user is running as root we ignore the HOME environment. It works badly with sudo.
 * Writing to $HOME as root implies security concerns that a multiplatform program cannot be assumed to handle.
 * @return The home directory. HOME environment is respected for non-root users if it exists.
 */
std::string getHome() {
	std::string res;
	int uid = getuid();
	const char* homeEnv = std::getenv("HOME");
	if ( uid != 0 && homeEnv) {
		//We only acknowlegde HOME if not root.
		res = homeEnv;
		return res;
	}
	struct passwd* pw = nullptr;
	struct passwd pwd;
	long bufsize = sysconf(_SC_GETPW_R_SIZE_MAX);
	if (bufsize < 1) {
		bufsize = 16384;
	}
	std::vector<char> buffer;
	buffer.resize(bufsize);
	int error_code = getpwuid_r(uid, &pwd, buffer.data(), buffer.size(), &pw);
	while (error_code == ERANGE) {
		// The buffer was too small. Try again with a larger buffer.
		bufsize *= 2;
		buffer.resize(bufsize);
		error_code = getpwuid_r(uid, &pwd, buffer.data(), buffer.size(), &pw);
	}
	if (error_code) {
		throw std::runtime_error("Unable to get passwd struct.");
	}
	const char* tempRes = pw->pw_dir;
	if (!tempRes) {
		throw std::runtime_error("User has no home directory");
	}
	res = tempRes;
	return res;
}

}  // namesapce internal
}  // namespace sago

#endif

#ifdef _WIN32
// Make sure we don't bring in all the extra junk with windows.h
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
// stringapiset.h depends on this
#include <windows.h>
// For SUCCEEDED macro
#include <winerror.h>
// For WideCharToMultiByte
#include <stringapiset.h>
// For SHGetFolderPathW and various CSIDL "magic numbers"
#include <shlobj.h>

namespace sago {
namespace internal {

std::string win32_utf16_to_utf8(const wchar_t* wstr) {
	checkNullPtr(wstr, "WIN32", "win32_utf16_to_utf8", "Input wchar_t* pointer is null");
	std::string res;
	// If the 6th parameter is 0 then WideCharToMultiByte returns the number of bytes needed to store the result.
	int actualSize = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, nullptr, 0, nullptr, nullptr);
	if (actualSize > 0) {
		//If the converted UTF-8 string could not be in the initial buffer. Allocate one that can hold it.
		std::vector<char> buffer(actualSize);
		actualSize = WideCharToMultiByte(CP_UTF8, 0, wstr, -1, &buffer[0], static_cast<int>(buffer.size()), nullptr, nullptr);
		res = buffer.data();
	}
	if (actualSize == 0) {
		// WideCharToMultiByte return 0 for errors.
		int error_code = GetLastError();
		std::string description = "UTF16 to UTF8 failed with error code: " + std::to_string(error_code);
		handleError("WIN32", error_code, "win32_utf16_to_utf8", description);
	}
	return res;
}

std::wstring win32_utf8_to_utf16(const char* str) {
	checkNullPtr(str, "WIN32", "win32_utf8_to_utf16", "Input char* pointer is null");
	std::wstring res;
	// If the 6th parameter is 0 then MultiByteToWideChar returns the number of bytes needed to store the result.
	int actualSize = MultiByteToWideChar(CP_UTF8, 0, str, -1, nullptr, 0);
	if (actualSize > 0) {
		//If the converted UTF-16 string could not be in the initial buffer. Allocate one that can hold it.
		std::vector<wchar_t> buffer(actualSize);
		actualSize = MultiByteToWideChar(CP_UTF8, 0, str, -1, &buffer[0], static_cast<int>(buffer.size()));
		res = buffer.data();
	}
	if (actualSize == 0) {
		// MultiByteToWideChar return 0 for errors.
		int error_code = GetLastError();
		std::string description = "UTF8 to UTF16 failed with error code: " + std::to_string(error_code);
		handleError("WIN32", error_code, "win32_utf8_to_utf16", description);
	}
	return res;
}

bool createDirectoryIfNotExists(const std::string& path) {
#ifdef _WIN32
	std::wstring widePath = win32_utf8_to_utf16(path.c_str());
	if (CreateDirectoryW(widePath.c_str(), nullptr)) {
		// Directory created successfully
		return true;
	}
	else {
		DWORD error = GetLastError();
		if (error == ERROR_ALREADY_EXISTS) {
			// Directory already exists
			return true;
		}
		else {
			// Failed to create directory
			std::string description = "Failed to create directory: " + path + ", error code: " + std::to_string(error);
			handleError("WIN32", error, "createDirectoryIfNotExists", description);
			// 在容错模式下返回false表示错误
			return false;
		}
	}
#else
	// For Unix-like systems (Linux, macOS)
	int status = mkdir(path.c_str(), S_IRWXU | S_IRWXG | S_IROTH | S_IXOTH);
	if (status == 0) {
		// Directory created successfully
		return true;
	}
	else {
		if (errno == EEXIST) {
			// Directory already exists
			return true;
		}
		else {
			// Failed to create directory
			std::string description = "Failed to create directory: " + path + ", error code: " + std::to_string(errno);
			handleError("UNIX", errno, "createDirectoryIfNotExists", description);
			// 在容错模式下返回false表示错误
			return false;
		}
	}
#endif
}

}  // namesapce internal
}  // namespace sago

class FreeCoTaskMemory {
	LPWSTR pointer = NULL;
public:
	explicit FreeCoTaskMemory(LPWSTR pointer) : pointer(pointer) {};
	~FreeCoTaskMemory() {
		CoTaskMemFree(pointer);
	}
};

static std::string GetKnownWindowsFolder(REFKNOWNFOLDERID folderId, const char* errorMsg) {
	LPWSTR wszPath = NULL;
	HRESULT hr;
	hr = SHGetKnownFolderPath(folderId, KF_FLAG_CREATE, NULL, &wszPath);
	FreeCoTaskMemory scopeBoundMemory(wszPath);

	if (!SUCCEEDED(hr)) {
		throw std::runtime_error(errorMsg);
	}
	return sago::internal::win32_utf16_to_utf8(wszPath);
}

static std::string GetAppData() {
	return GetKnownWindowsFolder(FOLDERID_RoamingAppData, "RoamingAppData could not be found");
}

static std::string GetAppDataCommon() {
	return GetKnownWindowsFolder(FOLDERID_ProgramData, "ProgramData could not be found");
}

static std::string GetAppDataLocal() {
	return GetKnownWindowsFolder(FOLDERID_LocalAppData, "LocalAppData could not be found");
}
#elif defined(__APPLE__)
#else
#include <map>
#include <fstream>
#include <sys/types.h>
// For strlen and strtok
#include <cstring>
#include <sstream>
//Typically Linux. For easy reading the comments will just say Linux but should work with most *nixes

static void throwOnRelative(const char* envName, const char* envValue) {
	if (envValue[0] != '/') {
		char buffer[200];
		std::snprintf(buffer, sizeof(buffer), "Environment \"%s\" does not start with an '/'. XDG specifies that the value must be absolute. The current value is: \"%s\"", envName, envValue);
		throw std::runtime_error(buffer);
	}
}



static std::string getLinuxFolderDefault(const char* envName, const char* defaultRelativePath) {
	std::string res;
	const char* tempRes = std::getenv(envName);
	if (tempRes) {
		throwOnRelative(envName, tempRes);
		res = tempRes;
		return res;
	}
	res = sago::internal::getHome() + "/" + defaultRelativePath;
	return res;
}

static void appendExtraFolders(const char* envName, const char* defaultValue, std::vector<std::string>& folders) {
	const char* envValue = std::getenv(envName);
	if (!envValue) {
		envValue = defaultValue;
	}
	sago::internal::appendExtraFoldersTokenizer(envName, envValue, folders);
}

#endif


namespace sago {

#if !defined(_WIN32) && !defined(__APPLE__)
namespace internal {
void appendExtraFoldersTokenizer(const char* envName, const char* envValue, std::vector<std::string>& folders) {
	std::stringstream ss(envValue);
	std::string value;
	while (std::getline(ss, value, ':')) {
		if (value[0] == '/') {
			folders.push_back(value);
		}
		else {
			//Unless the system is wrongly configured this should never happen... But of course some systems will be incorectly configured.
			//The XDG documentation indicates that the folder should be ignored but that the program should continue.
			std::cerr << "Skipping path \"" << value << "\" in \"" << envName << "\" because it does not start with a \"/\"\n";
		}
	}
}
}
#endif

std::string getDataHome() {
#ifdef _WIN32
	std::string path = GetAppData();
#elif defined(__APPLE__)
	std::string path = sago::internal::getHome()+"/Library/Application Support";
#else
	std::string path = getLinuxFolderDefault("XDG_DATA_HOME", ".local/share");
#endif
	if (!internal::createDirectoryIfNotExists(path)) {
		// 在容错模式下创建目录失败，返回空字符串
		return "";
	}
	return path;
}

std::string getConfigHome() {
#ifdef _WIN32
	std::string path = GetAppData();
#elif defined(__APPLE__)
	std::string path = sago::internal::getHome()+"/Library/Application Support";
#else
	std::string path = getLinuxFolderDefault("XDG_CONFIG_HOME", ".config");
#endif
	if (!internal::createDirectoryIfNotExists(path)) {
		// 在容错模式下创建目录失败，返回空字符串
		return "";
	}
	return path;
}

std::string getCacheDir() {
#ifdef _WIN32
	std::string path = GetAppDataLocal();
#elif defined(__APPLE__)
	std::string path = sago::internal::getHome()+"/Library/Caches";
#else
	std::string path = getLinuxFolderDefault("XDG_CACHE_HOME", ".cache");
#endif
	if (!internal::createDirectoryIfNotExists(path)) {
		// 在容错模式下创建目录失败，返回空字符串
		return "";
	}
	return path;
}

std::string getStateDir() {
#ifdef _WIN32
	std::string path = GetAppDataLocal();
#elif defined(__APPLE__)
	std::string path = sago::internal::getHome()+"/Library/Application Support";
#else
	std::string path = getLinuxFolderDefault("XDG_STATE_HOME", ".local/state");
#endif
	if (!internal::createDirectoryIfNotExists(path)) {
		// 在容错模式下创建目录失败，返回空字符串
		return "";
	}
	return path;
}

void appendAdditionalDataDirectories(std::vector<std::string>& homes) {
#ifdef _WIN32
	homes.push_back(GetAppDataCommon());
#elif !defined(__APPLE__)
	appendExtraFolders("XDG_DATA_DIRS", "/usr/local/share/:/usr/share/", homes);
#endif
}

void appendAdditionalConfigDirectories(std::vector<std::string>& homes) {
#ifdef _WIN32
	homes.push_back(GetAppDataCommon());
#elif !defined(__APPLE__)
	appendExtraFolders("XDG_CONFIG_DIRS", "/etc/xdg", homes);
#endif
}

#if !defined(_WIN32) && !defined(__APPLE__)
struct PlatformFolders::PlatformFoldersData {
	std::map<std::string, std::string> folders;
};

static void PlatformFoldersAddFromFile(const std::string& filename, std::map<std::string, std::string>& folders) {
	std::ifstream infile(filename.c_str());
	if (!infile.is_open()) {
		// File doesn't exist or can't be opened, this is normal
		return;
	}
	std::string line;
	int lineNumber = 0;
	while (std::getline(infile, line)) {
		lineNumber++;
		// Skip empty lines
		if (line.empty()) {
			continue;
		}
		// Skip comment lines
		if (line.at(0) == '#') {
			continue;
		}
		// Check if line starts with XDG_ and contains _DIR
		if (line.substr(0, 4) != "XDG_" || line.find("_DIR") == std::string::npos) {
			std::cerr << "WARNING: Ignoring invalid line " << lineNumber << " in \"" << filename << ": " << line << "\n";
			continue;
		}
		try {
			// Check for equals sign
			std::size_t splitPos = line.find('=');
			if (splitPos == std::string::npos) {
				std::cerr << "WARNING: Ignoring invalid line " << lineNumber << " in \"" << filename << ": Missing equals sign in: " << line << "\n";
				continue;
			}
			std::string key = line.substr(0, splitPos);
			// Check for opening quote
			std::size_t valueStart = line.find('"', splitPos);
			if (valueStart == std::string::npos) {
				std::cerr << "WARNING: Ignoring invalid line " << lineNumber << " in \"" << filename << ": Missing opening quote in: " << line << "\n";
				continue;
			}
			// Check for closing quote
			std::size_t valueEnd = line.find('"', valueStart+1);
			if (valueEnd == std::string::npos) {
				std::cerr << "WARNING: Ignoring invalid line " << lineNumber << " in \"" << filename << ": Missing closing quote in: " << line << "\n";
				continue;
			}
			std::string value = line.substr(valueStart+1, valueEnd - valueStart - 1);
			folders[key] = value;
		}
		catch (std::exception&  e) {
			std::cerr << "WARNING: Failed to process line " << lineNumber << " in \"" << filename << ": " << line << ". Error: "<< e.what() << "\n";
			continue;
		}
	}
}

static void PlatformFoldersFillData(std::map<std::string, std::string>& folders) {
	folders["XDG_DOCUMENTS_DIR"] = "$HOME/Documents";
	folders["XDG_DESKTOP_DIR"] = "$HOME/Desktop";
	folders["XDG_DOWNLOAD_DIR"] = "$HOME/Downloads";
	folders["XDG_MUSIC_DIR"] = "$HOME/Music";
	folders["XDG_PICTURES_DIR"] = "$HOME/Pictures";
	folders["XDG_PUBLICSHARE_DIR"] = "$HOME/Public";
	folders["XDG_TEMPLATES_DIR"] = "$HOME/.Templates";
	folders["XDG_VIDEOS_DIR"] = "$HOME/Videos";
	PlatformFoldersAddFromFile( getConfigHome()+"/user-dirs.dirs", folders);
	for (std::map<std::string, std::string>::iterator itr = folders.begin() ; itr != folders.end() ; ++itr ) {
		std::string& value = itr->second;
		if (value.compare(0, 5, "$HOME") == 0) {
			value = sago::internal::getHome() + value.substr(5, std::string::npos);
		}
	}
}
#endif

PlatformFolders::PlatformFolders() {
#if !defined(_WIN32) && !defined(__APPLE__)
	this->data = new PlatformFolders::PlatformFoldersData();
	try {
		PlatformFoldersFillData(data->folders);
	}
	catch (...) {
		delete this->data;
		throw;
	}
#endif
}

PlatformFolders::~PlatformFolders() {
#if !defined(_WIN32) && !defined(__APPLE__)
	delete this->data;
#endif
}

std::string PlatformFolders::getDocumentsFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Documents, "Failed to find My Documents folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Documents";
#else
	return data->folders["XDG_DOCUMENTS_DIR"];
#endif
}

std::string PlatformFolders::getDesktopFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Desktop, "Failed to find Desktop folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Desktop";
#else
	return data->folders["XDG_DESKTOP_DIR"];
#endif
}

std::string PlatformFolders::getPicturesFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Pictures, "Failed to find My Pictures folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Pictures";
#else
	return data->folders["XDG_PICTURES_DIR"];
#endif
}

std::string PlatformFolders::getPublicFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Public, "Failed to find the Public folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Public";
#else
	return data->folders["XDG_PUBLICSHARE_DIR"];
#endif
}

std::string PlatformFolders::getDownloadFolder1() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Downloads, "Failed to find My Downloads folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Downloads";
#else
	return data->folders["XDG_DOWNLOAD_DIR"];
#endif
}

std::string PlatformFolders::getMusicFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Music, "Failed to find My Music folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Music";
#else
	return data->folders["XDG_MUSIC_DIR"];
#endif
}

std::string PlatformFolders::getVideoFolder() const {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_Videos, "Failed to find My Video folder");
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Movies";
#else
	return data->folders["XDG_VIDEOS_DIR"];
#endif
}

std::string PlatformFolders::getSaveGamesFolder1() const {
#ifdef _WIN32
	//A dedicated Save Games folder was not introduced until Vista. For XP and older save games are most often saved in a normal folder named "My Games".
	//Data that should not be user accessible should be placed under GetDataHome() instead
	return GetKnownWindowsFolder(FOLDERID_Documents, "Failed to find My Documents folder")+"\\My Games";
#elif defined(__APPLE__)
	return sago::internal::getHome()+"/Library/Application Support";
#else
	return getDataHome();
#endif
}

std::string getDesktopFolder() {
	return PlatformFolders().getDesktopFolder();
}

std::string getDocumentsFolder() {
	return PlatformFolders().getDocumentsFolder();
}

std::string getDownloadFolder() {
	return PlatformFolders().getDownloadFolder1();
}

std::string getDownloadFolder1() {
	return getDownloadFolder();
}

std::string getPicturesFolder() {
	return PlatformFolders().getPicturesFolder();
}

std::string getPublicFolder() {
	return PlatformFolders().getPublicFolder();
}

std::string getMusicFolder() {
	return PlatformFolders().getMusicFolder();
}

std::string getVideoFolder() {
	return PlatformFolders().getVideoFolder();
}

std::string getSaveGamesFolder1() {
	return PlatformFolders().getSaveGamesFolder1();
}

std::string getSaveGamesFolder2() {
#ifdef _WIN32
	return GetKnownWindowsFolder(FOLDERID_SavedGames, "Failed to find Saved Games folder");
#else
	return PlatformFolders().getSaveGamesFolder1();
#endif
}

}  //namespace sago
