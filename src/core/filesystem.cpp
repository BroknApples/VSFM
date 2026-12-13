#include "filesystem.hpp"


/*************************************************************
*************************** Private **************************
*************************************************************/


fs::path Filesystem::_getRelativeOrAbsolutePath(const fs::path& path) {
  // If the path is absolute, then no changes need to happen. Assuming it exists.
  if (isPathAbsolute(path)) {
    return path;
  }
  // If the path is relative, then get the relative path and return that.
  else {
    return getAbsolutePathFromRelativePath(path);
  }
}


fs::path Filesystem::_getAvailablePath(const fs::path& path, bool is_directory) {
  // Path is free, so nothing needs to change.
  if (!exists(path)) return path;

  // Directories keep their whole name ("my.folder" shouldn't turn into "my - Copy.folder")
  const std::string BASE_NAME = is_directory ? path.filename().string() : path.stem().string();
  const std::string EXTENSION = is_directory ? "" : path.extension().string();

  // Try "name - Copy.ext" first, then "name - Copy (2).ext", "name - Copy (3).ext", etc.
  fs::path available_path = path;
  available_path.replace_filename(BASE_NAME + _EXISTING_FILE_APPENDAGE + EXTENSION);
  for (int i = 2; exists(available_path); i++) {
    available_path.replace_filename(BASE_NAME + _EXISTING_FILE_APPENDAGE + " (" + std::to_string(i) + ")" + EXTENSION);
  }

  return available_path;
}


// ------------------------------------- //
// -------- Static Declarations -------- //
// ------------------------------------- //
std::stack<fs::path> Filesystem::_history = std::stack<fs::path>{};
fs::path Filesystem::_current_dir = fs::path{};
std::pair<Filesystem::ClipboardActionType, std::vector<fs::path>> Filesystem::_clipboard = {};


/*************************************************************
****************** Constructors/Destructors ******************
*************************************************************/


/*************************************************************
*************************** Public ***************************
*************************************************************/


bool Filesystem::init() {
  // Config MUST be initialized before calling this function
  if (!Config::isInitialized()) {
    eprintln("Error: Please call 'Config::init()' before 'Filesystem::init()'");
    return false;
  }

  // Setup clipboard and history
  _history = std::stack<fs::path>{}; // TODO: Setup history system.
  _clipboard = std::make_pair(ClipboardActionType::NONE, std::vector<fs::path>{});

  // Set the starting directory to the saved default.
  // If the saved default is missing or doesn't exist anymore, fall back to the executable's directory.
  const std::string DEFAULT_DIRECTORY = Config::getString(Config::Keys::DEFAULT_DIRECTORY, _SYS_ROOT);
  if (Filesystem::setCurrentDirectory(DEFAULT_DIRECTORY)) return true;

  eprintln("Warning: Default directory '", DEFAULT_DIRECTORY, "' does not exist, using the executable's directory instead.");
  return Filesystem::setCurrentDirectory(getExecutableDirectoryPath());
}


void Filesystem::addToClipboard(ClipboardActionType type, const fs::path& path) {
  _clipboard = std::make_pair(type, std::vector{path});
}


void Filesystem::addToClipboard(ClipboardActionType type, const std::vector<fs::path>& paths) {
  _clipboard = std::make_pair(type, paths);
}


void Filesystem::applyClipboardAction(fs::path dest_dirpath, bool overwrite_existing) {
  // Get path from relative/absolute
  dest_dirpath = _getRelativeOrAbsolutePath(dest_dirpath);

  // Destination path MUST be a directory
  if (!isDirectory(dest_dirpath)) {
    eprintln("Error: Cannot apply the clipboard onto a non-directory file.");
    return;
  }

  // Get clipboard data
  ClipboardActionType& type = _clipboard.first;
  std::vector<fs::path>& files = _clipboard.second;

  switch (type) {
    case ClipboardActionType::NONE: {
      // Do nothing.
      return;
    }
    // Duplicate files into another location
    case ClipboardActionType::COPY: {
      // For each file in the list, call copy() with:
      //  file = the original path
      //  (dest_path/file.filename()) = the original filename appended to the destination directory's path
      for (fs::path& file : files) {
        copy(file, (dest_dirpath/file.filename()), "", overwrite_existing);
      }

      break;
    }
    // Rename files into another location
    case ClipboardActionType::CUT: {
      // For each file in the list, call rename() with:
      //  file = the original path
      //  (dest_dirpath/file.filename()).string() = the original filename appended to the destination directory's path
      for (fs::path& file : files) {
        rename(file, (dest_dirpath/file.filename()).string(), overwrite_existing);
      }

      break;
    }
    // Default statement is unreachable as ClipboardActionType is an ENUM CLASS not just an ENUM
    default: {
      assert(false && "Unreachable code!");
    }
  }

  // Clear the clipboard
  clearClipboard();
}


void Filesystem::clearClipboard() {
  _clipboard.first = ClipboardActionType::NONE;
  _clipboard.second.clear();
}


fs::path Filesystem::getExecutablePath() {
  /**
   * NOTE: Hasn't been tested on other operating systems as of yet.
   * Just theoretically works, chatgpt'd the other OS's so idk for
   * sure.
   */

  // WINDOWS
  #if defined(_WIN32)
    // NOTE: Uses the wide (W) version so paths with non-ASCII characters work.
    wchar_t buffer[MAX_PATH];
    GetModuleFileNameW(NULL, buffer, MAX_PATH);
    return std::filesystem::path(buffer);

  // LINUX
  #elif defined(__linux__)
    char buffer[PATH_MAX];
    ssize_t len = readlink("/proc/self/exe", buffer, sizeof(buffer) - 1);
    if (len != -1) {
      buffer[len] = '\0';
      return std::filesystem::path(buffer);
    }

    // Error
    return fs::path{};

  // APPLE
  #elif defined(__APPLE__)
    char buffer[PATH_MAX];
    uint32_t size = sizeof(buffer);
    if (_NSGetExecutablePath(buffer, &size) == 0) {
      char resolved[PATH_MAX];
      if (realpath(buffer, resolved) != nullptr) return std::filesystem::path(resolved);
    }

    // Error
    return fs::path{};

  // Fallback
  #else
    // This shouldn't be possible on 99.99% of machines, but you never know.
    eprintln("Error: Unsupported Operating System.");
    return fs::path{};
  #endif
}


fs::path Filesystem::getExecutableDirectoryPath() {
  // Same thing as the executable's path, just one level up. (Empty paths stay empty on error)
  return getExecutablePath().parent_path();
}


const fs::path Filesystem::getCurrentDirectoryPath() {
  return _current_dir;
}


bool Filesystem::setCurrentDirectory(fs::path dir_path) {
  // Get path from relative/absolute
  dir_path = _getRelativeOrAbsolutePath(dir_path).lexically_normal();

  // If the path is NOT a directory, DO NOT reassign the _current_dir var.
  if (!exists(dir_path) || !isDirectory(dir_path)) return false;

  _current_dir = dir_path;
  return true;
}


// TODO: Ignore all files that are operating system-managed for the following few functions.
//
// Probaly wanna add a parameter to each function called like
// "ignore_os_files" and "ignore_hidden_files" with default values set to TRUE


const std::vector<fs::path> Filesystem::getFilesInCurrentDirectory() {
  return getFilesInDirectory(_current_dir);
}


const std::vector<fs::path> Filesystem::getFilesInDirectory(const fs::path& dir_path) {
  // Special Case: OS is Windows and attempting to get the root's files
  #ifdef _WIN32
    // When on Windows, if the root is attempting to be accessed, instead return each drive's path
    if (dir_path == _SYS_ROOT || dir_path == _SYS_ROOT_ALT) {
      // DEBUG Print
      println("'dir_path' is ROOT!");

      std::vector<fs::path> roots;

      // Get the number of logical drives
      DWORD count = GetLogicalDriveStringsW(0, nullptr);
      if (count == 0) return roots; // Failed call

      // Get the actual drive data
      std::vector<wchar_t> buffer(count);
      DWORD ret = GetLogicalDriveStringsW(count, buffer.data());
      if (ret == 0) return roots; // Failed call

      // Place drives into the return value 'roots'
      for (wchar_t* p = buffer.data(); *p; p += std::wcslen(p) + 1) {
        roots.emplace_back(p); // Each root | Example: L"C:\\"
      }

      // Return gathered drives
      return roots;
    }
  #endif // _WIN32

  // Get path from relative/absolute
  const fs::path DIR_PATH = _getRelativeOrAbsolutePath(dir_path);

  // Return empty vector if the path is NOT a directory
  if (!isDirectory(DIR_PATH)) return {};

  // Return all paths in the directory
  std::vector<fs::path> paths;
  try {
    // Use skip_permission_denied to prevent crashing on system folders
    auto iter = fs::directory_iterator(
      DIR_PATH, 
      fs::directory_options::skip_permission_denied
    );

    for (const auto& entry : iter) {
      // Check if the entry is a directory we can actually enter
      if (entry.is_directory()) {
        try {
          // Attempt to open the sub-directory briefly to check access
          fs::directory_iterator sub_iter(entry.path(), fs::directory_options::skip_permission_denied);
          paths.push_back(entry.path());
        } catch (const fs::filesystem_error&) {
          // If we can't open it, we don't add it to the 'paths' vector
          println("Skipping restricted folder: " + entry.path().u8string());
          continue; 
        }
      } else {
        paths.push_back(entry.path());
      }
    }
  } catch (const fs::filesystem_error& e) {
    // Log the error and return what we have (or an empty vector)
    println("Access Denied or Error: " + std::string(e.what()));
  }

  // The OS returns files in whatever order it wants (usually "1, 10, 11, 2, ..."), so sort them.
  sortNaturally(paths);
  return paths;
}


const std::vector<fs::path> Filesystem::getFilesInCurrentDirectoryRecursive() {
  return getFilesInDirectoryRecursive(_current_dir);
}


const std::vector<fs::path> Filesystem::getFilesInDirectoryRecursive(const fs::path& dir_path) {
  // NEVER run the recursive version when on the system root OR when the current
  // directory's size is over "<SOME_SIZE>"
  if (dir_path == _SYS_ROOT || dir_path == _SYS_ROOT_ALT) {
    println("'dir_path' is ROOT!");

    // TODO: Add some checker for file size. If the directory is over like 1GB
    // or something in size it would take forever to check.
    return getFilesInDirectory(dir_path);
  }  

  // Get path from relative/absolute
  const fs::path DIR_PATH = _getRelativeOrAbsolutePath(dir_path);

  // Return empty vector if the path is NOT a directory
  if (!isDirectory(DIR_PATH)) return {};

  // Return all paths in the directory
  std::vector<fs::path> paths;
  try {
    // skip_permission_denied is critical for recursive calls to avoid crashing on subfolders
    auto iter = fs::recursive_directory_iterator(
      DIR_PATH, 
      fs::directory_options::skip_permission_denied
    );

    for (auto it = fs::begin(iter); it != fs::end(iter); ) {
      try {
        const fs::directory_entry& entry = *it;
        
        if (entry.is_directory()) {
          try {
            // "Peek" check: attempt to open the folder briefly
            fs::directory_iterator test_open(entry.path(), fs::directory_options::skip_permission_denied);

            // If successful, allow recursion. NOTE: The folder itself is NOT added, only its contents.
            ++it;
          } catch (const fs::filesystem_error&) {
            // If access is denied, skip this folder and don't go deeper
            println("Skipping restricted folder: " + entry.path().u8string());
            it.disable_recursion_pending();
            ++it; 
          }
        } else {
          // Normal file, just add it
          paths.push_back(entry.path());
          ++it;
        }
      } catch (const fs::filesystem_error& e) {
        // Catch any errors that happen during the iteration step itself
        println("Recursion Step Error: " + std::string(e.what()));
        it.disable_recursion_pending();
        ++it; 
      }
    }
  } catch (const fs::filesystem_error& e) {
    println("Recursive Access Denied or Error: " + std::string(e.what()));
  }

  // The OS returns files in whatever order it wants (usually "1, 10, 11, 2, ..."), so sort them.
  sortNaturally(paths);
  return paths;
}


bool Filesystem::naturalLess(const fs::path& a, const fs::path& b) {
  // Compare one folder/file name at a time so files stay grouped with their folder.
  auto a_it = a.begin();
  auto b_it = b.begin();
  for (; a_it != a.end() && b_it != b.end(); ++a_it, ++b_it) {
    // NOTE: native() is a std::wstring on Windows and a std::string everywhere else.
    const auto& A = a_it->native();
    const auto& B = b_it->native();

    size_t i = 0, j = 0;
    while (i < A.size() && j < B.size()) {
      const bool A_IS_DIGIT = (A[i] >= '0' && A[i] <= '9');
      const bool B_IS_DIGIT = (B[j] >= '0' && B[j] <= '9');

      // Both are numbers, so compare the whole number by its value.
      if (A_IS_DIGIT && B_IS_DIGIT) {
        // Skip leading zeros ("007" == "7")
        while (i < A.size() && A[i] == '0') i++;
        while (j < B.size() && B[j] == '0') j++;

        // Find where each number ends
        size_t a_end = i, b_end = j;
        while (a_end < A.size() && A[a_end] >= '0' && A[a_end] <= '9') a_end++;
        while (b_end < B.size() && B[b_end] >= '0' && B[b_end] <= '9') b_end++;

        // More digits = bigger number. Same amount of digits = compare digit by digit.
        if ((a_end - i) != (b_end - j)) return (a_end - i) < (b_end - j);
        for (; i < a_end; i++, j++) {
          if (A[i] != B[j]) return A[i] < B[j];
        }
        continue;
      }

      // Otherwise, compare the characters without caring about upper/lower case.
      const auto A_CHAR = std::towlower(static_cast<wint_t>(A[i]));
      const auto B_CHAR = std::towlower(static_cast<wint_t>(B[j]));
      if (A_CHAR != B_CHAR) return A_CHAR < B_CHAR;
      i++;
      j++;
    }

    // One name is the start of the other ("page" vs "page2"), the shorter one goes first.
    if ((A.size() - i) != (B.size() - j)) return (A.size() - i) < (B.size() - j);

    // Names are the same according to the natural order ("01" vs "1"), so fall back to an exact
    // comparison to keep the order consistent.
    if (A != B) return A < B;
  }

  // Every compared part was equal, so the path with less parts goes first ("dir/a" before "dir/a/b").
  return (a_it == a.end()) && (b_it != b.end());
}


void Filesystem::sortNaturally(std::vector<fs::path>& paths) {
  std::sort(paths.begin(), paths.end(), naturalLess);
}


const int Filesystem::getTotalNumberOfFilesInDirectory(const fs::path& dir_path) {
  // Get path from relative/absolute
  const fs::path DIR_PATH = _getRelativeOrAbsolutePath(dir_path);

  // Return 0 if the path is NOT a directory
  if (!isDirectory(DIR_PATH)) return 0;

  int count = 0;
  try {
    for (const auto& entry : fs::directory_iterator(DIR_PATH, fs::directory_options::skip_permission_denied)) {
      if (isRegularFile(entry.status())) count++;
    }
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
  }

  return count;
}


const int Filesystem::getTotalNumberOfFilesInDirectoryRecursive(const fs::path& dir_path) {
  // NEVER run the recursive version when on the system root OR when the current
  // directory's size is over "<SOME_SIZE>"
  if (dir_path == _SYS_ROOT || dir_path == _SYS_ROOT_ALT) {
    println("'dir_path' is ROOT!");

    // TODO: Add some checker for file size. If the directory is over like 1GB
    // or something in size it would take forever to check.
    return getTotalNumberOfFilesInDirectory(dir_path);
  }  

  // Get path from relative/absolute
  const fs::path DIR_PATH = _getRelativeOrAbsolutePath(dir_path);

  // Return 0 if the path is NOT a directory
  if (!isDirectory(DIR_PATH)) return 0;

  int count = 0;
  try {
    for (const auto& entry : fs::recursive_directory_iterator(DIR_PATH, fs::directory_options::skip_permission_denied)) {
      if (isRegularFile(entry.status())) count++;
    }
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
  }

  return count;
}


fs::path Filesystem::getParentDirectoryPath(fs::path dir_path) {
  return dir_path.parent_path();
}



bool Filesystem::exists(fs::path path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);

  return fs::exists(path);
}


bool Filesystem::existsInCurrentDirectory(fs::path path) {
  return existsInDirectory(path, _current_dir);
}


bool Filesystem::existsInDirectory(fs::path path, fs::path parent_dir_path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);
  parent_dir_path = _getRelativeOrAbsolutePath(parent_dir_path);

  // Check if the file/directory even exists
  if (!exists(path) || !exists(parent_dir_path)) return false;
  
  // Check if the parent of the path is the passed 'parent_dir_path'
  const fs::path PATH_PARENT = path.parent_path();
  return (PATH_PARENT == parent_dir_path);
}


bool Filesystem::isPathAbsolute(const fs::path& path) {
  return path.is_absolute();
}


bool Filesystem::isPathRelative(const fs::path& path) {
  return path.is_relative();
}


fs::path Filesystem::getAbsolutePathFromRelativePath(const fs::path& path, const fs::path& parent_dir_path) {
  // If the path is already absolute, then just simply return the given path.
  if (isPathAbsolute(path)) return path;

  // Get the base path
  fs::path base_path; 
  if (parent_dir_path == fs::path{} || !isPathAbsolute(parent_dir_path)) {
    // Default variable used OR the parent directory isn't absolute, so use '_current_dir'
    base_path = _current_dir;
  }
  else {
    base_path = parent_dir_path;
  }

  // Return the path with ./'s & ../'s removed
  return (base_path/path).lexically_normal();
}


bool Filesystem::isDirectory(fs::path path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);

  // Path must exist to be a directory.
  if (!exists(path)) return false;

  return fs::is_directory(path);
}


bool Filesystem::isDirectory(const fs::file_status& status) {
  return fs::is_directory(status);
}


bool Filesystem::isRegularFile(fs::path path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);

  // Path must exist to be a directory.
  if (!exists(path)) return false;

  return fs::is_regular_file(path);
}


bool Filesystem::isRegularFile(const fs::file_status& status) {
  return fs::is_regular_file(status);
}


bool Filesystem::isSystemFile(fs::path path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);
  
  // File must exist to check.
  if (!exists(path)) return false;

  #if defined(_WIN32)
    // NOTE: Uses the wide (W) version so paths with non-ASCII characters work.
    DWORD attrs = GetFileAttributesW(path.wstring().c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return false;
    return (attrs & FILE_ATTRIBUTE_SYSTEM) != 0;
  #else
    struct stat st;
    if (stat(path.string().c_str(), &st) != 0) return false;

    // Consider "system file" if:
    // - Owned by root (uid 0), OR
    // - Is a special file (not a regular file)
    if (st.st_uid == 0) return true;
    if (!S_ISREG(st.st_mode)) return true; // device, socket, fifo, symlink, etc.

    return false;
  #endif
}


bool Filesystem::isProtectedFile(fs::path path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);
  
  // File must exist to check.
  if (!exists(path)) return false;

  #if defined(_WIN32)
    // Attempt to open the file
    HANDLE hFile = CreateFileW(
      path.wstring().c_str(),
      GENERIC_READ,
      0,                // no sharing: request exclusive access
      NULL,
      OPEN_EXISTING,
      FILE_ATTRIBUTE_NORMAL,
      NULL
    );

    // Error during opening
    if (hFile == INVALID_HANDLE_VALUE) {
      DWORD err = GetLastError();

      // Locked/protected by another process
      if (err == ERROR_SHARING_VIOLATION) return true;

      // Some other failure (file not found, permission denied, etc.)
      return false; 
    }

    // Cleanup && Success, so return false
    CloseHandle(hFile);
    return false;
  #else
    int fd = open(path.string().c_str(), O_RDONLY);

    // Error during opening, so it must be protected somehow (permission denied, etc.)
    if (fd == -1) return true; 

    // Try a non-blocking advisory lock
    if ((flock(fd, LOCK_EX | LOCK_NB) != 0) && (errno == EWOULDBLOCK)) {
      // Another process has an advisory lock
      close(fd);
      return true; 
    }

    // Cleanup && Success,so return false.
    close(fd);
    return false;
  #endif
}


bool Filesystem::isHiddenFile(fs::path path) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);

  // File must exist to check.
  if (!exists(path)) return false;

  #if defined(_WIN32)
    // Windows hidden files have a 'hidden' attribute attached to them
    DWORD attrs = GetFileAttributesW(path.wstring().c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return false;
    return (attrs & FILE_ATTRIBUTE_HIDDEN) != 0;
  #else
    // On POSIX, hidden = starts with '.'
    const std::string filename = path.filename().string();
    return !filename.empty() && filename[0] == '.';
  #endif
}


bool Filesystem::isImageFile(const fs::path& path) {
  // Lowercase the extension so ".JPG" and ".jpg" both match.
  std::string extension = path.extension().string();
  std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });

  return std::find(_IMAGE_EXTENSIONS.begin(), _IMAGE_EXTENSIONS.end(), extension) != _IMAGE_EXTENSIONS.end();
}


bool Filesystem::createDirectory(fs::path parent_dir_path, const std::string& new_dirname) {
  // TODO: Create an overload for passing the full filepath to the function, not in two seperate parts.
  
  // Get path from relative/absolute
  parent_dir_path = _getRelativeOrAbsolutePath(parent_dir_path);

  // If there already exists a file with that name, return false early.
  if (exists(parent_dir_path/new_dirname)) return false;

  try {
    return fs::create_directory(parent_dir_path/new_dirname);
  }
  catch (const fs::filesystem_error& e) {
    // Usually happens when the parent directory doesn't exist or access is denied.
    eprintln("Error: ", e.what());
    return false;
  }
}


// TODO: Add overloads for all the functions below that take strings for names and paths


bool Filesystem::remove(fs::path path, bool force_remove) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);

  // Can't remove what's not there :)
  if (!exists(path)) return false;
  
  try {
    if (force_remove) {
      // Removes any non-locked directory
      return (fs::remove_all(path) > 0);
    }
    else {
      // NOTE: Only removes EMPTY directories
      return fs::remove(path);
    }
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::removeDirectory(fs::path dir_path, bool force_remove) {
  // Get path from relative/absolute
  dir_path = _getRelativeOrAbsolutePath(dir_path);

  // Can't remove what's not there :) | Also needs to be a directory
  if (!exists(dir_path) || !isDirectory(dir_path)) return false;

  try {
    if (force_remove) {
      // Removes any non-locked directory
      return (fs::remove_all(dir_path) > 0);
    }
    else {
      // NOTE: Only removes EMPTY directories
      return fs::remove(dir_path);
    }
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::removeFile(fs::path file_path) {
  // Get path from relative/absolute
  file_path = _getRelativeOrAbsolutePath(file_path);

  // Can't remove what's not there :) | Also cannot be a directory
  if (!exists(file_path) || !isRegularFile(file_path)) return false;

  try {
    return fs::remove(file_path);
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::rename(fs::path path, const std::string& new_name, bool overwrite_existing) {
  // Get path from relative/absolute
  path = _getRelativeOrAbsolutePath(path);

  try {
    fs::path modified_path = path;

    // If the new path name is absolute, then simply set it to that, otherwise change the filename itself.
    if (isPathAbsolute(new_name)) {
      modified_path = fs::path{new_name};
    }
    else {
      modified_path.replace_filename(new_name);
    }

    // TODO: Implement a renaming system for the file to overwrite, just in case the rename fails.
    //       It wasn't renamed anyways, so we shouldn't lose the original file too.
    if (overwrite_existing) {
      // Remove existing then rename
      remove(modified_path, true);
    }
    else if (exists(modified_path)) {
      // NOTE: fs::rename() silently replaces existing files, so this has to be checked manually.
      eprintln("Error: Cannot rename to '", modified_path, "', a file with that name already exists.");
      return false;
    }

    fs::rename(path, modified_path);
    return true;
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::renameDirectory(fs::path dir_path, const std::string& new_dirname, bool overwrite_existing) {
  // Get path from relative/absolute
  dir_path = _getRelativeOrAbsolutePath(dir_path);

  try {
    // MUST be a directory
    if (!isDirectory(dir_path)) return false;

    fs::path modified_dir_path = dir_path;

    // If the new path name is absolute, then simply set it to that, otherwise change the filename itself.
    if (isPathAbsolute(new_dirname)) {
      modified_dir_path = fs::path{new_dirname};
    }
    else {
      modified_dir_path.replace_filename(new_dirname);
    }

    // TODO: Implement a renaming system for the file to overwrite, just in case the rename fails.
    //       It wasn't renamed anyways, so we shouldn't lose the original file too.
    if (overwrite_existing) {
      // Remove existing then rename
      removeDirectory(modified_dir_path, true);
    }
    else if (exists(modified_dir_path)) {
      // NOTE: fs::rename() can silently replace existing files, so this has to be checked manually.
      eprintln("Error: Cannot rename to '", modified_dir_path, "', a file with that name already exists.");
      return false;
    }

    fs::rename(dir_path, modified_dir_path);
    return true;
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::renameFile(fs::path file_path, const std::string& new_filename, bool overwrite_existing) {
  // Get path from relative/absolute
  file_path = _getRelativeOrAbsolutePath(file_path);

  try {
    // Src path is not a regular file.
    if (!isRegularFile(file_path)) return false;

    fs::path modified_file_path = file_path;

    // If the new path name is absolute, then simply set it to that, otherwise change the filename itself.
    if (isPathAbsolute(new_filename)) {
      modified_file_path = fs::path{new_filename};
    }
    else {
      modified_file_path.replace_filename(new_filename);
    }

    // TODO: Implement a renaming system for the file to overwrite, just in case the rename fails.
    //       It wasn't renamed anyways, so we shouldn't lose the original file too.
    if (overwrite_existing) {
      // Remove existing then rename
      removeFile(modified_file_path);
    }
    else if (exists(modified_file_path)) {
      // NOTE: fs::rename() silently replaces existing files, so this has to be checked manually.
      eprintln("Error: Cannot rename to '", modified_file_path, "', a file with that name already exists.");
      return false;
    }

    fs::rename(file_path, modified_file_path);
    return true;
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::copy(fs::path src_path, fs::path dest_path, const std::string& new_name, bool overwrite_existing) {
  // Get path from relative/absolute
  src_path = _getRelativeOrAbsolutePath(src_path);
  dest_path = _getRelativeOrAbsolutePath(dest_path);

  // TODO: Limit src_path to some size like 500mb or something. (maybe make a setting in the json)

  // Replace the destination dir_path with new_name
  if (new_name != "") {
    dest_path.replace_filename(new_name);
  }

  // If the file exists, append something to the basename.
  // NOTE: Checks the SOURCE for being a directory, since that's what's actually being copied.
  if (!overwrite_existing) {
    dest_path = _getAvailablePath(dest_path, isDirectory(src_path));
  }

  // TODO: Check if the extension types are the same.
  
  try {
    // Get the copy options
    fs::copy_options copy_options = fs::copy_options::recursive | (overwrite_existing ? fs::copy_options::overwrite_existing : fs::copy_options::recursive);

    // TODO: Create renaming system for the removed file so it can be recovered if copying fails.
    if (overwrite_existing) {
      remove(dest_path);
    }

    println("Copying '", src_path, "' to '", dest_path, "'");

    fs::copy(src_path, dest_path, copy_options);
    return true;
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::copyDirectory(fs::path src_dir_path, fs::path dest_dir_path, const std::string& new_dirname, bool overwrite_existing) {
  // Get path from relative/absolute
  src_dir_path = _getRelativeOrAbsolutePath(src_dir_path);
  dest_dir_path = _getRelativeOrAbsolutePath(dest_dir_path);

  // Src path is not a directory.
  if (!isDirectory(src_dir_path)) return false;

  // TODO: Limit Src_dir_path to some size like 500mb or something. (maybe make a setting in the json)

  // Replace the destination dir_path with new_dirname
  if (new_dirname != "") {
    dest_dir_path.replace_filename(new_dirname);
  }

  // If the file exists, append something to the basename.
  if (!overwrite_existing) {
    dest_dir_path = _getAvailablePath(dest_dir_path, true);
  }
  
  try {
    // Get the copy options
    fs::copy_options copy_options = fs::copy_options::recursive | (overwrite_existing ? fs::copy_options::overwrite_existing : fs::copy_options::recursive);

    // TODO: Create renaming system for the removed file so it can be recovered if copying fails.
    if (overwrite_existing) {
      removeDirectory(dest_dir_path);
    }

    fs::copy(src_dir_path, dest_dir_path, copy_options);
    return true;
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}


bool Filesystem::copyFile(fs::path src_file_path, fs::path dest_file_path, const std::string& new_filename, bool overwrite_existing) {
  // Get path from relative/absolute
  src_file_path = _getRelativeOrAbsolutePath(src_file_path);
  dest_file_path = _getRelativeOrAbsolutePath(dest_file_path);

  // Src path is not a regular file.
  if (!isRegularFile(src_file_path)) return false;

  // Replace the destination dir_path with new_filename
  if (new_filename != "") {
    dest_file_path.replace_filename(new_filename);
  }

  // If the file exists, append something to the basename.
  if (!overwrite_existing) {
    dest_file_path = _getAvailablePath(dest_file_path, false);
  }
  
  try {
    // Get the copy options
    fs::copy_options copy_options = overwrite_existing ? fs::copy_options::overwrite_existing : fs::copy_options::none;

    // TODO: Create renaming system for the removed file so it can be recovered if copying fails.
    if (overwrite_existing) {
      removeFile(dest_file_path);
    }

    fs::copy_file(src_file_path, dest_file_path, copy_options);
    return true;
  }
  catch (const fs::filesystem_error& e) {
    eprintln("Error: ", e.what());
    return false;
  }
}
