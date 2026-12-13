#ifndef LOGFILE_HPP
#define LOGFILE_HPP


#include <string>
#include <vector>
#include <fstream>


/**
 * @brief Writes program/merge logs to a file.
 *
 * TODO: Implement.
 */
class Logfile {
  private:
    std::vector<std::string> _buffer; /** Lines waiting to be written to the log file. */

  public:
    /**
     * @brief Default Constructor.
     */
    Logfile() = default;

};


#endif // LOGFILE_HPP
