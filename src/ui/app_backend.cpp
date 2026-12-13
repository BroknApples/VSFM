#include "app_backend.hpp"


namespace fs = std::filesystem;


/*************************************************************
*************************** Private **************************
*************************************************************/


void AppBackend::_refreshFilesystemUi() {
  // Get files & fill vector that will be used in the UI
  std::vector<fs::path> files = Filesystem::getFilesInDirectory(_toPath(_current_filesystem_path));
  QVector<FileItem> items;
  items.reserve(files.size());
  for (const fs::path &path : files) {
    bool is_dir = Filesystem::isDirectory(path);

    // Drives ("C:\") don't have a filename, so show the whole path instead.
    const bool IS_DRIVE = path.filename().empty() && path == path.root_path();

    FileItem item;
    item.filename = IS_DRIVE ? _toQString(path) : _toQString(path.filename());
    item.full_path = _toQString(path);
    item.icon = IS_DRIVE ? "💽" : (is_dir ? "📁" : "📄");
    item.is_dir = is_dir;

    items.push_back(item);
  }

  _filesystem_model.setFiles(items);
}


fs::path AppBackend::_toPath(const QString& path) {
  // NOTE: fs::u8path is deprecated in C++20, swap to fs::path(std::u8string) when upgrading.
  return fs::u8path(path.toStdString());
}


QString AppBackend::_toQString(const fs::path& path) {
  // NOTE: In C++17, u8string() returns a std::string containing UTF-8 data.
  return QString::fromUtf8(path.u8string().c_str());
}


bool AppBackend::_isDriveListPath(const QString& path) {
  #ifdef _WIN32
    // Both "/" and "\" are treated as the drive list by Filesystem::getFilesInDirectory()
    return (path == "/" || path == "\\");
  #else
    // Other systems have a real root directory, so there is no drive list.
    return false;
  #endif
}


void AppBackend::_setMergeStatus(const QString& status) {
  _merge_status = status;
  emit mergeStatusChanged();
}


/*************************************************************
****************** Constructors/Destructors ******************
*************************************************************/


AppBackend::AppBackend(QObject *parent) : QObject(parent) {
  _active_merge_config = MergeConfig();
  _path_history.clear();
  _path_index = -1;

  setFilesystemPath(QDir::homePath());
}

/*************************************************************
*************************** Public ***************************
*************************************************************/


int AppBackend::getMergeCount() const {
  const std::vector<fs::path>& MERGE_LIST = _active_merge_config.getMergeList();

  // Empty paths are freed indexes, so don't count them.
  return static_cast<int>(std::count_if(MERGE_LIST.begin(), MERGE_LIST.end(), [](const fs::path& path) {
    return !path.empty();
  }));
}


Q_INVOKABLE void AppBackend::merge() {
  // Can't merge nothing, or into nowhere.
  if (getMergeCount() == 0) {
    _setMergeStatus("Add some files to the merge first (click the '+' on a file).");
    return;
  }
  if (_active_merge_config.getDestinationDirectory().empty()) {
    _setMergeStatus("Pick a destination folder first.");
    return;
  }

  // 1. Set a naming sequence if one isn't set (the MergeManager expects one)
  if (!_active_merge_config.hasNamingSequence()) {
    _active_merge_config.setNamingSequence(std::make_unique<NumericalNamingSequence>());
  }

  // Save the options set in the UI, since moving the config wipes them.
  const std::vector<fs::path> MERGE_LIST = _active_merge_config.getMergeList();
  const fs::path DEST_DIR = _active_merge_config.getDestinationDirectory();
  const bool REMOVE_SOURCES = _active_merge_config.getRemoveSourcePostCopyFlag();
  const bool IMAGES_ONLY = _active_merge_config.getImagesOnlyFlag();

  // Count what's already in the destination so the user knows if the merge was added onto other files.
  const size_t PREEXISTING_COUNT = Filesystem::isDirectory(DEST_DIR) ? Filesystem::getFilesInDirectory(DEST_DIR).size() : 0;

  // 2. MOVE the config into a unique_ptr to pass to the Manager
  // This avoids the "use of deleted function" error
  auto ptr = std::make_unique<MergeConfig>(std::move(_active_merge_config));

  // 3. Start the merge
  const bool SUCCESS = MergeManager::startMerge(std::move(ptr));

  // 4. Reset the config (it was moved-from) and restore the UI options so they match what's shown.
  _active_merge_config = MergeConfig();
  _active_merge_config.setDestinationDirectory(DEST_DIR);
  _active_merge_config.setRemoveSourcePostCopyFlag(REMOVE_SOURCES);
  _active_merge_config.setImagesOnlyFlag(IMAGES_ONLY);

  if (SUCCESS) {
    if (PREEXISTING_COUNT > 0) {
      _setMergeStatus("Merge complete! The destination already had " + QString::number(PREEXISTING_COUNT)
                      + " files, so numbering continued after them: " + _toQString(DEST_DIR));
    }
    else {
      _setMergeStatus("Merge complete! Files were merged into: " + _toQString(DEST_DIR));
    }
  }
  else {
    // Failed, so put the files back in the merge list so the user doesn't have to re-select them all.
    for (const fs::path& path : MERGE_LIST) {
      if (!path.empty()) _active_merge_config.addFileToMergeList(path);
    }
    _setMergeStatus("Merge failed. Check the console for details.");
  }

  // Merge list changed, so the UI needs to update its order badges.
  emit mergeListChanged();

  // Files may have been created/removed in the current directory.
  refreshFileList();
}


Q_INVOKABLE void AppBackend::addFileToMerge(const QString &filename) {
  // NOTE: If 'filename' is already absolute, the '/' operator simply returns it.
  const fs::path FULL_PATH = _toPath(_current_filesystem_path)/_toPath(filename);
  _active_merge_config.addFileToMergeList(FULL_PATH);
  emit mergeListChanged();
}


Q_INVOKABLE void AppBackend::removeFileFromMerge(const QString &filename) {
  const fs::path FULL_PATH = _toPath(_current_filesystem_path)/_toPath(filename);
  _active_merge_config.removeFileFromMergeList(FULL_PATH);
  emit mergeListChanged();
}


Q_INVOKABLE void AppBackend::enterSubdirectory(const QString &directory_name) {
  const fs::path NEW_PATH = _toPath(_current_filesystem_path)/_toPath(directory_name);
  setFilesystemPath(_toQString(NEW_PATH));
}


Q_INVOKABLE bool AppBackend::setDestinationPath(const QString& dest_path) {
  // Dialogs hand over "file:///C:/..." urls, so convert those to a normal local path.
  QString local_path = dest_path.trimmed();
  if (local_path.startsWith("file:")) local_path = QUrl(local_path).toLocalFile();

  // Empty path clears the destination.
  if (local_path.isEmpty()) {
    _active_merge_config.setDestinationDirectory(fs::path{});
    emit destinationPathChanged();
    return true;
  }

  const fs::path DEST_DIR = _toPath(local_path).lexically_normal();

  // NOTE: Every rejection still emits destinationPathChanged() so the UI resets to the last valid destination.
  // Relative paths would depend on whatever folder is open, so they aren't allowed.
  if (!Filesystem::isPathAbsolute(DEST_DIR)) {
    _setMergeStatus("Destination must be a full path, like C:/Users/You/Pictures/Merged");
    emit destinationPathChanged();
    return false;
  }

  // Must be a directory, OR not exist yet with a parent that does (the merge will create it).
  if (Filesystem::exists(DEST_DIR) && !Filesystem::isDirectory(DEST_DIR)) {
    _setMergeStatus("Destination is a file, not a folder.");
    emit destinationPathChanged();
    return false;
  }
  if (!Filesystem::exists(DEST_DIR) && !Filesystem::isDirectory(DEST_DIR.parent_path())) {
    _setMergeStatus("Destination's parent folder doesn't exist.");
    emit destinationPathChanged();
    return false;
  }

  _active_merge_config.setDestinationDirectory(DEST_DIR);
  emit destinationPathChanged();

  // Let the user know if the folder will be made for them.
  if (Filesystem::exists(DEST_DIR)) _setMergeStatus("Destination set.");
  else _setMergeStatus("Destination set. The folder will be created when merging.");
  return true;
}


Q_INVOKABLE void AppBackend::useCurrentFolderAsDestination() {
  // Can't create a folder in the list of drives.
  if (_isDriveListPath(_current_filesystem_path)) {
    _setMergeStatus("Open a drive or folder first.");
    return;
  }

  // Use "Merged" unless it already has files in it, then try "Merged (2)", "Merged (3)", etc.
  // That way a new merge never gets mixed in with an old one by accident.
  const fs::path CURRENT_PATH = _toPath(_current_filesystem_path);
  auto isUsable = [](const fs::path& path) {
    std::error_code ec; // NOTE: error_code version so a locked folder counts as "not usable" instead of throwing.
    return !Filesystem::exists(path) || (Filesystem::isDirectory(path) && fs::is_empty(path, ec) && !ec);
  };

  fs::path dest_dir = CURRENT_PATH/_toPath(_DEFAULT_DESTINATION_DIRNAME);
  for (int i = 2; !isUsable(dest_dir); i++) {
    dest_dir = CURRENT_PATH/_toPath(_DEFAULT_DESTINATION_DIRNAME + " (" + QString::number(i) + ")");
  }

  setDestinationPath(_toQString(dest_dir));
}


Q_INVOKABLE QUrl AppBackend::pathToUrl(const QString& path) const {
  return QUrl::fromLocalFile(path);
}


Q_INVOKABLE void AppBackend::setNamingSequence(const QString& naming_sequence) {
  // TODO: Pick the sequence based on 'naming_sequence' once more sequences exist.
  _active_merge_config.setNamingSequence(std::make_unique<NumericalNamingSequence>());
}


Q_INVOKABLE void AppBackend::setRemoveSources(const bool value) {
  _active_merge_config.setRemoveSourcePostCopyFlag(value);
}


Q_INVOKABLE void AppBackend::setImagesOnly(const bool value) {
  _active_merge_config.setImagesOnlyFlag(value);
}


Q_INVOKABLE void AppBackend::goBack() {
  // Set new path index & update current path
  if (_path_index > 0 && _path_index < (int)_path_history.size()) {
    _path_index--;
    setFilesystemPath(_path_history[_path_index], false);
  }
}


Q_INVOKABLE void AppBackend::goForward() {
  // Set new path index & update current path
  if (_path_index + 1 < (int)_path_history.size()) {
    _path_index++;
    setFilesystemPath(_path_history[_path_index], false);
  }
}


Q_INVOKABLE void AppBackend::goToParentDirectory() {
  // Already showing every drive, nothing is above this.
  if (_isDriveListPath(_current_filesystem_path)) {
    println("Already at the drive list.");
    return;
  }

  const fs::path CURRENT_PATH = _toPath(_current_filesystem_path);

  // Check if a parent actually exists to avoid navigating into empty space
  if (CURRENT_PATH.has_parent_path() && CURRENT_PATH != CURRENT_PATH.root_path()) {
    setFilesystemPath(_toQString(CURRENT_PATH.parent_path()));
  }
  else {
    #ifdef _WIN32
      // At the top of a drive (C:/), so go up to the list of every drive.
      setFilesystemPath(_DRIVE_LIST_PATH);
    #else
      // At '/', which is the real root on non-Windows systems.
      println("Already at root directory.");
    #endif
  }
}


Q_INVOKABLE void AppBackend::refreshFileList() {
  // Don't add a refresh to the history
  setFilesystemPath(_current_filesystem_path, false);
}


Q_INVOKABLE int AppBackend::getFileOrder(QString filename) {
  const int idx = _active_merge_config.getIndexInMergeList(_toPath(filename));
  return (idx != -1) ? (idx + 1) : 0;
}


Q_INVOKABLE void AppBackend::setFilesystemPath(const QString &path, const bool update_history) {
  // Update the Filesystem singleton's path. If the path isn't a valid directory, stay where we are.
  if (!Filesystem::setCurrentDirectory(_toPath(path))) {
    eprintln("Error: '", path.toStdString(), "' is not a valid directory.");
    return;
  }

  // Update the path in the filesystem model
  _current_filesystem_path = path;
  emit currentPathChanged();

  // Wipe history past the current index if we are not at the end.
  if (update_history) {
    if (_path_index < (int)_path_history.size() - 1) {
      _path_history.erase(_path_history.begin() + _path_index + 1, _path_history.end());
    }

    // Append current path to history
    _path_history.push_back(path);
    _path_index++;
  }

  // Refresh UI
  _refreshFilesystemUi();
}