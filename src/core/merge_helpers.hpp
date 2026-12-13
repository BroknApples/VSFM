#ifndef MERGE_HELPERS_HPP
#define MERGE_HELPERS_HPP


#include <filesystem>
#include <sstream>
#include <iomanip>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdarg>

#include "../misc/printer.hpp"


namespace fs = std::filesystem;


/***********************************************************
******************* beg Naming Sequences *******************
***********************************************************/


/**
 * @brief Defines the sequence used for naming files in a merge.
 * 
 * NOTE: This can be used within plugins to add custom file merging naming sequences
 * 
 * ----------
 * 
 * NON-CONSTRUCTABLE CLASS - Use as a blueprint.
 */
class NamingSequence {
  private:
    /** How many files will be included in the merge. */
    int _total_files = 0;


  protected:
    /**
     * @brief Enforce Non-Constructable Class
     */
    NamingSequence() = default;


  public:
    /**
     * @brief Virtual Destructor. Required since derived sequences are deleted through a NamingSequence pointer.
     */
    virtual ~NamingSequence() = default;


    /**
     * @brief Sets the total number of files that will be included in the merge.
     * @param total_files: New total number of files.
     * 
     * ---------------
     * 
     * VIRTUAL FUNCTION. Default version simply sets the variable.
     */
    virtual void setTotalFiles(int total_files) {
      _total_files = total_files;
    }


    /**
     * @brief Tells the sequence what files are already in the destination directory, so it can avoid
     *        reusing their names. NOTE: Called BEFORE setTotalFiles().
     * @param existing_files: Files already inside the destination directory.
     *
     * ---------------
     *
     * VIRTUAL FUNCTION. Default version does nothing.
     */
    virtual void setExistingFiles(const std::vector<fs::path>& existing_files) {}


    /**
     * @brief Gets the next name in the sequence
     * @param filepath: Path of the file to rename.
     * @returns std::string: The next name in the sequence.
     * 
     * ---------------
     * 
     * VIRTUAL FUNCTION. Default version returns the inputted value.
     */
    virtual const std::string getNextName(const fs::path& filepath) {
      return filepath.string();
    }
};


/**
 * @brief Naming sequence which renames files to incrementing numerical values.
 */
class NumericalNamingSequence : public NamingSequence {
  private:
    /** Current number to use for the filename. */
    int _current_num;

    /** Number of zeroes used to pad the filename. */
    int _zero_padding;


  public:
    /**
     * @brief Constructs a new object with '_current_num' and '_zero_padding' both set to 1.
     */
    NumericalNamingSequence() : _current_num(1), _zero_padding(1) {}


    /**
     * @brief Sets the total number of files and calculates zero padding at the same time.
     * @param total_files: Total number of files included in the merge.
     * 
     * ---------
     *
     * OVERRIDE FUNCTION
     */
    void setTotalFiles(int total_files) override {
      // Call base method
      NamingSequence::setTotalFiles(total_files);

      // Calculate the zero padding from the LAST number that will be used (it may not start at 1)
      const int LAST_NUM = _current_num + std::max(total_files, 1) - 1;
      _zero_padding = std::to_string(LAST_NUM).size();
    }


    /**
     * @brief Starts the numbering after the highest numbered file already in the destination.
     *        Example: destination has "1.jpg" to "40.jpg", so the merge starts at "41.jpg".
     * @param existing_files: Files already inside the destination directory.
     *
     * ---------
     *
     * OVERRIDE FUNCTION
     */
    void setExistingFiles(const std::vector<fs::path>& existing_files) override {
      int highest_num = 0;
      for (const fs::path& file : existing_files) {
        // Only files named with just a number count ("12.jpg" counts, "12 - Copy.jpg" doesn't)
        const std::string STEM = file.stem().string();
        if (STEM.empty() || STEM.size() > 9) continue; // Too long to fit in an int
        if (!std::all_of(STEM.begin(), STEM.end(), [](char c) { return c >= '0' && c <= '9'; })) continue;

        highest_num = std::max(highest_num, std::stoi(STEM));
      }

      _current_num = highest_num + 1;
    }


    /**
     * @brief Gets the next name in the sequence
     * @param filepath: Path of the file to rename.
     * @returns std::string: Zero-padded number with the original file's extension appended.
     * 
     * ---------
     *
     * OVERRIDE FUNCTION
     */
    const std::string getNextName(const fs::path& filepath) override {
      // Write the number using an ostringstream
      std::ostringstream oss;
      oss << std::setw(_zero_padding) << std::setfill('0') << _current_num;

      // Increment '_current_num' and return the string with the correct file extension appended
      _current_num++;
      return (oss.str() + filepath.extension().string());
    }
};


/***********************************************************
******************* end Naming Sequences *******************
***********************************************************/


#endif // MERGE_HELPERS_HPP
