#include "merge_config.hpp"


/*************************************************************
*************************** Private **************************
*************************************************************/


/*************************************************************
****************** Constructors/Destructors ******************
*************************************************************/


MergeConfig::MergeConfig()
  : _merge_list()
  , _freed_indexes()
  , _naming_sequence(nullptr)
  , _dest_dir()
  , _unpack_subdirectories(false)
  , _remove_source_post_copy(false)
  , _overwrite_existing(false)
  , _images_only(true) {}


MergeConfig::~MergeConfig() {}


/*************************************************************
*************************** Public ***************************
*************************************************************/


bool MergeConfig::addFileToMergeList(const fs::path& file) {
  // Don't add empty and system files.
  if (file == fs::path{} || file == "") return false;

  // File must exist to add it. It also cannot be a system file.
  if (!Filesystem::exists(file) || Filesystem::isSystemFile(file)) return false;

  // Don't add the same file twice.
  if (existsInMergeList(file)) return false;

  // TODO: Add a setting that makes it so it doesn't check if
  // there are any empty index, but rather always pushes to the back

  // If the freed indexes queue isn't empty, then use a value from it.
  if (!_freed_indexes.empty()) {
    // Get the lowest empty index.
    int lowest_free_index = _freed_indexes.top();
    _freed_indexes.pop();

    // Set value at the free index to the file's path.
    _merge_list[lowest_free_index] = file;

    // Log data & return
    println("Added ", file, " to the merge list at index [", lowest_free_index, "].");
    return true;
  }

  // No empty index, so add to the back.
  _merge_list.push_back(file);

  // Log data
  println("Added '", file, "' to the merge list at index [", (_merge_list.size() - 1), "].");
  return true;
}


bool MergeConfig::addFilesToMergeList(const std::vector<fs::path>& files) {
  // TODO: Make it so the files need to be added in a location that has enough space for them.
  // Like a group of 10 files cannot go into indexes 0-4 if they are open.
  
  // Just call the singular file add function on each.
  for (const fs::path& file : files) {
    addFileToMergeList(file);
  }

  return true;
}


void MergeConfig::removeFileFromMergeList(const fs::path& file) {
  // Empty paths mark freed indexes, so they should never be "removed" (would free the same index twice).
  if (file.empty()) return;

  // Check if the file exists before attempting to remove.
  if (!existsInMergeList(file)) return;

  // Get the iterator that points to the file's location in the vector
  auto it = std::find(_merge_list.begin(), _merge_list.end(), file);

  if (it != _merge_list.end()) {
    // Get index and remove file
    int index = std::distance(_merge_list.begin(), it);
    
    // TODO: Implement merge list shrinking option
    // if (SOME_OPTION) {
    //   _merge_list.erase(it);
    // }
    // else {
    //    *it = fs::path{};
    // }
    *it = fs::path{}; // Set value found to an empty fs::path

    // Add index to the freed indexes queue.
    _freed_indexes.push(index);

    // Log data
    println("Removed '", file, "' from the merge list at index [", index, "].");
  }
}


void MergeConfig::removeFilesFromMergeList(const std::vector<fs::path>& files) {
  // NOTE: removeFileFromMergeList() already skips files that aren't in the list,
  // so just call it on each one.
  for (const fs::path& file : files) {
    removeFileFromMergeList(file);
  }
}


void MergeConfig::clearMergeList() {
  _merge_list.clear();

  // Freed indexes point into the old list, so they MUST be cleared too.
  _freed_indexes = decltype(_freed_indexes){};
  
  // Log process
  println("Emptied the merge list.");
}


bool MergeConfig::existsInMergeList(const fs::path& file) {
  return std::find(_merge_list.begin(), _merge_list.end(), file) != _merge_list.end();
}


bool MergeConfig::existsInMergeList(const std::vector<fs::path>& files) {
  for (const fs::path& file : files) {
    if (std::find(_merge_list.begin(), _merge_list.end(), file) == _merge_list.end()) {
      return false;
    }
  }

  return true;
}


int MergeConfig::getIndexInMergeList(const fs::path& file) {
  auto it = std::find(_merge_list.begin(), _merge_list.end(), file);
  
  if (it != _merge_list.end()) {
    return std::distance(_merge_list.begin(), it);
  }

  // Doesn't exist in the list
  return -1;
}


const std::vector<fs::path>& MergeConfig::getMergeList() const {
  return _merge_list;
}