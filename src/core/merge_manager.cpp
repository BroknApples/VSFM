#include "merge_manager.hpp"


/*************************************************************
*************************** Private **************************
*************************************************************/


// ------------------------------ //
// ----- Static Declarations ---- //
// ------------------------------ //


std::vector<std::pair<float, std::unique_ptr<MergeConfig>>> MergeManager::_active_merges{};
std::vector<std::unique_ptr<MergeConfig>> MergeManager::_completed_merges{};


// -------------------------------- //
// ----- Function Declarations ---- //
// -------------------------------- //


void MergeManager::_restoreFiles(const std::vector<fs::path>& preexisting_paths, const fs::path& dest_dir, bool dest_dir_created) {
  // The merge made the destination directory, so nothing of the user's is in there. Remove all of it.
  if (dest_dir_created) {
    Filesystem::removeDirectory(dest_dir, true);
    return;
  }

  // Otherwise, ONLY remove the files that weren't there before the merge started.
  // NOTE: Files overwritten with the 'overwrite existing' flag cannot be recovered yet.
  for (const fs::path& path : Filesystem::getFilesInDirectory(dest_dir)) {
    if (std::find(preexisting_paths.begin(), preexisting_paths.end(), path) == preexisting_paths.end()) {
      Filesystem::remove(path, true);
    }
  }
}


bool MergeManager::_shouldMergeFile(const fs::path& file, bool images_only, const fs::path& dest_dir) {
  // Only regular files can be merged. (Nested subdirectories are skipped when not unpacking)
  if (!Filesystem::isRegularFile(file)) return false;

  // Skip files the OS manages or hides (desktop.ini, Thumbs.db, .DS_Store, etc.)
  if (Filesystem::isHiddenFile(file)) return false;
  #ifdef _WIN32
    // NOTE: Only checked on Windows, since on other systems this flags every file owned by root.
    if (Filesystem::isSystemFile(file)) return false;
  #endif

  /** NOTE: Images only flag setting. Skips metadata files (.json, .txt, etc.) that downloaders leave next to images. */
  if (images_only && !Filesystem::isImageFile(file)) return false;

  // Skip anything already inside the destination, otherwise merging into one of the source
  // folders (or re-merging the output folder) would copy those files a second time.
  // NOTE: Can't name this 'RELATIVE', windows.h #defines that.
  const fs::path PATH_FROM_DEST = file.lexically_relative(dest_dir);
  if (!PATH_FROM_DEST.empty() && *PATH_FROM_DEST.begin() != "..") return false;

  return true;
}


std::vector<fs::path> MergeManager::_gatherMergeFiles(const std::vector<fs::path>& merge_list, bool unpack_subdirectories, bool images_only, const fs::path& dest_dir) {
  std::vector<fs::path> files;
  for (const fs::path& path : merge_list) {
    // Empty paths are freed indexes in the merge list, skip them.
    if (path.empty()) continue;

    // If file is a directory, don't add itself, but rather add its contents
    if (Filesystem::isDirectory(path)) {
      /** NOTE: Unpack subdirectories flag setting */
      // NOTE: Both functions return the files sorted naturally ("2.jpg" before "10.jpg")
      const std::vector<fs::path> dir_files = unpack_subdirectories
        ? Filesystem::getFilesInDirectoryRecursive(path)
        : Filesystem::getFilesInDirectory(path);

      for (const fs::path& f : dir_files) {
        if (_shouldMergeFile(f, images_only, dest_dir)) files.push_back(f);
      }
    }
    // Add one per file.
    else if (_shouldMergeFile(path, images_only, dest_dir)) {
      files.push_back(path);
    }
  }

  // The same file can be reached twice (e.g. a folder AND a file inside of it were both added).
  // Keep only the first time it shows up so it isn't merged twice.
  std::vector<fs::path> unique_files;
  std::set<fs::path> seen_files;
  unique_files.reserve(files.size());
  for (const fs::path& file : files) {
    // insert().second is only true the first time a path is inserted.
    if (seen_files.insert(file.lexically_normal()).second) {
      unique_files.push_back(file);
    }
  }

  return unique_files;
}


bool MergeManager::_attemptFileCopying(std::vector<fs::path>& original_paths, const fs::path& filename, const fs::path& dest_dir, NamingSequence& naming_sequence, bool overwrite_existing) {
  // Copy passes ==> Add path to the original_paths vector
  if (Filesystem::copy(filename, (dest_dir/filename.filename()), naming_sequence.getNextName(filename), overwrite_existing)) {
    original_paths.push_back(filename);
    return true;
  }

  // Failure ==> Caller is responsible for restoring files.
  return false;
}


/*************************************************************
****************** Constructors/Destructors ******************
*************************************************************/


/*************************************************************
*************************** Public ***************************
*************************************************************/


bool MergeManager::startMerge(std::unique_ptr<MergeConfig> merge_config) {
  println("Starting Merge...");

  // TODO: Actually add a helper function that does all this, add it to a
  // thread for processing. ig ill need a processing queue too then.

  // Can't merge without a config, naming sequence, or destination.
  if (merge_config == nullptr) {
    eprintln("Error: Cannot start a merge without a merge config.");
    return false;
  }
  if (!merge_config->hasNamingSequence()) {
    eprintln("Error: Cannot start a merge without a naming sequence.");
    return false;
  }
  if (merge_config->getDestinationDirectory().empty()) {
    eprintln("Error: Cannot start a merge without a destination directory.");
    return false;
  }

  /******************** Get merge config data ********************/

  const std::vector<fs::path> MERGE_LIST    = merge_config->getMergeList();
  NamingSequence& naming_sequence           = merge_config->getNamingSequence();
  const fs::path DEST_DIR                   = merge_config->getDestinationDirectory();
  const bool UNPACK_SUBDIRECTORIES          = merge_config->getUnpackSubdirectoriesFlag();
  const bool REMOVE_SOURCE_POST_COPY        = merge_config->getRemoveSourcePostCopyFlag();
  const bool OVERWRITE_EXISTING             = merge_config->getOverwriteExistingFlag();
  const bool IMAGES_ONLY                    = merge_config->getImagesOnlyFlag();

  /***************************************************************/

  // ----------------------------------------- //
  // ---------- Pre-merge processes ---------- //
  // ----------------------------------------- //

  // Append the new merge config to the 'active merges' list with a progress value of 0.0f
  _active_merges.emplace_back(0.0f, std::move(merge_config));

  // Get the iterator to the merge config in the list. Used later when cleaning up.
  auto config_iterator = std::prev(_active_merges.end());

  // TODO: Check if any directory within the merge_list is the parent of the destination directory.
  // Cannot happen if REMOVE_SOURCE_POST_COPY is on.
  if (REMOVE_SOURCE_POST_COPY) {
    // TODO: Gonna have to check recursively too.
    
    // TODO: Update 'false' to some condition.
    if (false) return false;
  }

  // Get every file included in the merge. The same list is used for counting AND copying so they always match.
  const std::vector<fs::path> MERGE_FILES = _gatherMergeFiles(MERGE_LIST, UNPACK_SUBDIRECTORIES, IMAGES_ONLY, DEST_DIR);
  const int TOTAL_FILES = static_cast<int>(MERGE_FILES.size());

  // Everything was filtered out, so don't bother creating an empty destination.
  if (TOTAL_FILES == 0) {
    eprintln("Error: No files to merge.", IMAGES_ONLY ? " (Only images are being merged)" : "");
    _active_merges.erase(config_iterator);
    return false;
  }

  // Create destination directory if it doesn't already exist.
  bool dest_dir_created = false;
  std::vector<fs::path> preexisting_paths;
  if (!Filesystem::exists(DEST_DIR)) {
    if (!Filesystem::createDirectory(DEST_DIR.parent_path(), DEST_DIR.filename().string())) {
      eprintln("Error: Could not create the destination directory '", DEST_DIR, "'.");
      _active_merges.erase(config_iterator);
      return false;
    }
    dest_dir_created = true;
  }
  else {
    // Save what's already in the destination so a failed merge doesn't delete it.
    preexisting_paths = Filesystem::getFilesInDirectory(DEST_DIR);
  }

  // Tell the naming sequence what's already in the destination so new names continue after them
  // instead of colliding. (Collisions turned into "1 - Copy.jpg" sitting right next to "1.jpg")
  // NOTE: MUST be called before setTotalFiles().
  naming_sequence.setExistingFiles(preexisting_paths);

  // Update size of the merge in the naming sequence.
  naming_sequence.setTotalFiles(TOTAL_FILES);

  // Start Timer
  IntervalTimer timer;
  timer.start();

  /********************* beg Merge Process *********************/

  // These are the paths to the original locations of the files. Used to remove/restore files.
  std::vector<fs::path> original_paths;
  bool success = true;
  for (const fs::path& file : MERGE_FILES) {
    if (!_attemptFileCopying(original_paths, file, DEST_DIR, naming_sequence, OVERWRITE_EXISTING)) {
      success = false;
      break;
    }

    // Update completion percentage in the _active_merges vector.
    config_iterator->first = static_cast<float>(original_paths.size()) / static_cast<float>(TOTAL_FILES);
  }

  /********************* end Merge Process *********************/

  // End Timer
  timer.end();
  double diff = timer.diff_s();

  // ------------------------------------------ //
  // ----- Error during the merge process ----- //
  // ------------------------------------------ //
  if (!success) {
    eprintln("Error: Merge failed, restoring files...");
    _restoreFiles(preexisting_paths, DEST_DIR, dest_dir_created);

    // Failed merge. Remove from the active list.
    // TODO: Keep failed merges somewhere so they can be shown in the UI.
    _active_merges.erase(config_iterator);
    return false;
  }

  // ---------------------------------------------------------- //
  // ----- Merge was a success, so do post-merge content. ----- //
  // ---------------------------------------------------------- //

  /** NOTE: Remove source post-copy flag setting */
  if (REMOVE_SOURCE_POST_COPY) {
    // ONLY remove the files that were actually copied. Force removing the directories in the
    // merge list would also delete anything that was skipped (nested folders, the destination, etc.)
    for (const fs::path& file : original_paths) {
      Filesystem::removeFile(file);
    }

    // Clean up any directories in the merge list that are now empty.
    for (const fs::path& path : MERGE_LIST) {
      if (path.empty() || !Filesystem::isDirectory(path)) continue;

      // Gather the nested subdirectories so they can be removed deepest-first.
      std::vector<fs::path> subdirectories;
      try {
        for (const auto& entry : fs::recursive_directory_iterator(path, fs::directory_options::skip_permission_denied)) {
          if (entry.is_directory()) subdirectories.push_back(entry.path());
        }
      }
      catch (const fs::filesystem_error& e) {
        eprintln("Error: ", e.what());
      }

      // Children always have longer paths than their parents, so sort by length (longest first).
      std::sort(subdirectories.begin(), subdirectories.end(), [](const fs::path& a, const fs::path& b) {
        return a.native().size() > b.native().size();
      });

      // NOTE: Non-forced removal ONLY removes EMPTY directories, so anything left over is kept.
      for (const fs::path& subdirectory : subdirectories) {
        Filesystem::removeDirectory(subdirectory);
      }
      Filesystem::removeDirectory(path);
    }
  }

  // TODO: Write to the log file

  // Completed merge. Move from active->completed list
  _completed_merges.push_back(std::move(config_iterator->second));
  _active_merges.erase(config_iterator);

  println("Merge Complete. Copied ", original_paths.size(), " files in ", diff, "s.");
  return true;
}
