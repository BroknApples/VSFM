#ifndef MERGE_MANAGER_HPP
#define MERGE_MANAGER_HPP


#include <vector>
#include <set>
#include <algorithm>

#include "filesystem.hpp"
#include "merge_config.hpp"
#include "../misc/printer.hpp"
#include "../misc/interval_timer.hpp"


/**
 * @brief Does the actual merging work for a MergeConfig. Responsible for writing logfiles as well.
 *  
 * ------------------
 * 
 * STATIC ONLY CLASS
 */
class MergeManager {
  private:
    /** 
     * Active merge processes running on some number of threads.
     * 
     * NOTE:
     *      float = percentage of merge completion
     *      MergeConfig = merge process
     */
    static std::vector<std::pair<float, std::unique_ptr<MergeConfig>>> _active_merges;

    /**
     * Completed merge processes. Useful for checking the past history of merges that ran while the program was active.
     * 
     * TODO: 
     *       Load data into this on startup from some log file.
     *       The log file should be overwritten completely every time.
     *       Data can be removed from this list by simply clicking delete on it.
     *       This data needs to include the files included, what they were renamed to and stuff like that.
     */
    static std::vector<std::unique_ptr<MergeConfig>> _completed_merges;


    /***************************************************************/
    /********************** Private Functions **********************/
    /***************************************************************/


    /**
     * @brief Restore the destination directory since there was some issue during the merge.
     *        Deletes the copied files while leaving anything that was already in the destination alone.
     * @param preexisting_paths: Paths that were already inside the destination directory before the merge started.
     * @param dest_dir: Directory the files were copied to.
     * @param dest_dir_created: Was the destination directory created by this merge? If so, the whole directory is removed.
     */
    static void _restoreFiles(const std::vector<fs::path>& preexisting_paths, const fs::path& dest_dir, bool dest_dir_created);


    /**
     * @brief Checks if a file should be included in the merge.
     *        Skips directories, hidden/system files, non-images (if 'images_only'), and anything already in the destination.
     * @param file: File to check.
     * @param images_only: Should ONLY image files be merged?
     * @param dest_dir: Destination directory of the merge.
     * @returns bool: True if the file should be merged, otherwise false.
     */
    static bool _shouldMergeFile(const fs::path& file, bool images_only, const fs::path& dest_dir);


    /**
     * @brief Gathers every file that will be included in the merge, in merge order.
     *        Folders are merged in the order they were added, and the files inside each folder are sorted naturally.
     *        NOTE: Directories are never returned, only the files inside of them. Each file is only returned once.
     * @param merge_list: List of files/directories selected for the merge.
     * @param unpack_subdirectories: Should the contents of nested subdirectories be included? If false, nested subdirectories are skipped.
     * @param images_only: Should ONLY image files be merged?
     * @param dest_dir: Destination directory of the merge. Files already inside of it are skipped.
     * @returns std::vector<fs::path>: List of files to copy.
     */
    static std::vector<fs::path> _gatherMergeFiles(const std::vector<fs::path>& merge_list, bool unpack_subdirectories, bool images_only, const fs::path& dest_dir);


    /**
     * @brief Attempt to copy the files to the new location in the merge process.
     * @param original_paths: Vector containing the original paths of all the merged files
     * @param filename: File to attempt copying of.
     * @param dest_dir: Destination folder of the new filename.
     * @param naming_sequence: NamingSequence& class used for renaming.
     * @param overwrite_existing: Should the file overwrite an existing file.
     * @returns bool: True/False of success.
     */
    static bool _attemptFileCopying(std::vector<fs::path>& original_paths, const fs::path& filename, const fs::path& dest_dir, NamingSequence& naming_sequence, bool overwrite_existing);


  public:
    /**
     * @brief Enforce Static Class
     */
    MergeManager() = delete;


    /**
     * @brief Gets a list of the active merges and their completion progress.
     * @returns std::vector<std::pair<float, std::unique_ptr<MergeConfig>>>&: List of pairs formatted as such: { PercentComplete : MergeConfig }
     */
    static const std::vector<std::pair<float, std::unique_ptr<MergeConfig>>>& getActiveMerges() {
      return _active_merges;
    }


    /**
     * @brief Gets a list of the already completed merges
     * @returns std::vector<std::unique_ptr<MergeConfig>>&: List of past completed merges.
     */
    static const std::vector<std::unique_ptr<MergeConfig>>& getCompletedMerges() {
      return _completed_merges;
    }

    
    /**
     * @brief Start a new merge process.
     * @param merge_config: Config data for the merge.
     * @returns bool: True/False of success.
     */
    static bool startMerge(std::unique_ptr<MergeConfig> merge_config);
};


#endif // MERGE_MANAGER_HPP
