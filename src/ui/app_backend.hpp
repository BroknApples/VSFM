#ifndef APP_BACKEND_HPP
#define APP_BACKEND_HPP


#include <filesystem>

#include <QObject>
#include <QDebug>
#include <QDir>
#include <QUrl>

#include "../core/merge_manager.hpp"
#include "../core/merge_config.hpp"
#include "filesystem_model.hpp"


/**
 * @brief Defines the QML implementations of the C++ logic.
 * 
 * NOTE: This is where the outermost wrappers for code should go.
 * As such, this class will include most of the "core/" logic
 */
class AppBackend : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString current_filesystem_path READ getCurrentFilesystemPath NOTIFY currentPathChanged)
  Q_PROPERTY(QString current_display_path READ getCurrentDisplayPath NOTIFY currentPathChanged)
  Q_PROPERTY(FilesystemModel* filesystem_model READ getFilesystemModel CONSTANT)
  Q_PROPERTY(QString destination_path READ getDestinationPath NOTIFY destinationPathChanged)
  Q_PROPERTY(int merge_count READ getMergeCount NOTIFY mergeListChanged)
  Q_PROPERTY(QString merge_status READ getMergeStatus NOTIFY mergeStatusChanged)


  private:
    /** Path that lists every drive instead of a real directory. (Windows only, on other systems this is the real root) */
    inline static const QString _DRIVE_LIST_PATH = "/";

    /** Name of the folder created by useCurrentFolderAsDestination() */
    inline static const QString _DEFAULT_DESTINATION_DIRNAME = "Merged";

    MergeConfig _active_merge_config;     /** Merge config that the UI is currently editing. */
    FilesystemModel _filesystem_model;    /** Model containing the files shown in the file explorer. */
    QString _current_filesystem_path;     /** Path currently shown in the path bar. */
    std::vector<QString> _path_history;   /** Every path navigated to. Used for back/forward navigation. */
    int _path_index;                      /** Index of the current path in '_path_history'. */
    QString _merge_status;                /** Message shown in the footer about the last merge action. */


    /**
     * @brief Refresh the files listed in the UI application
     */
    void _refreshFilesystemUi();


    /**
     * @brief Converts a QString into a std::filesystem::path.
     *        NOTE: Needed since fs::path(std::string) uses the system's codepage on Windows, NOT UTF-8.
     * @param path: Path as a QString.
     * @returns fs::path: Path as a std::filesystem::path.
     */
    static std::filesystem::path _toPath(const QString& path);


    /**
     * @brief Converts a std::filesystem::path into a QString.
     * @param path: Path as a std::filesystem::path.
     * @returns QString: Path as a QString.
     */
    static QString _toQString(const std::filesystem::path& path);


    /**
     * @brief Checks if a path is the special "all drives" path. NOTE: Always false when not on Windows.
     * @param path: Path to check.
     * @returns bool: True if the path lists every drive, otherwise false.
     */
    static bool _isDriveListPath(const QString& path);


    /**
     * @brief Sets the merge status message and notifies the UI.
     * @param status: New status message.
     */
    void _setMergeStatus(const QString& status);


  public:
    /**
     * @brief Constructs parent object
     * @param parent: Parent QObject. Default = nullptr
     */
    explicit AppBackend(QObject *parent = nullptr);


    /**
     * @brief Returns the current path to the filesystem
     * @returns QString: Path currently shown in the path bar.
     */
    QString getCurrentFilesystemPath() const {
      return _current_filesystem_path;
    }


    /**
     * @brief Returns a user-friendly version of the current path
     * @returns QString: "This PC" when viewing every drive, otherwise the current path.
     */
    QString getCurrentDisplayPath() const {
      return _isDriveListPath(_current_filesystem_path) ? QString("This PC") : _current_filesystem_path;
    }


    /**
     * @brief Gets the file model
     * @returns FilesystemModel*: Pointer to the model used by the file explorer.
     */
    FilesystemModel* getFilesystemModel() {
      return &_filesystem_model;
    }


    /**
     * @brief Gets the destination directory of the merge
     * @returns QString: Path to the destination directory, or an empty string if none is set.
     */
    QString getDestinationPath() const {
      return _toQString(_active_merge_config.getDestinationDirectory());
    }


    /**
     * @brief Gets how many files/directories are in the merge list
     * @returns int: Number of items in the merge list. (Freed indexes are not counted)
     */
    int getMergeCount() const;


    /**
     * @brief Gets the status message of the last merge action
     * @returns QString: Status message.
     */
    QString getMergeStatus() const {
      return _merge_status;
    }


    /**
     * @brief Merges the selected files into one directory
     */
    Q_INVOKABLE void merge();


    /**
     * @brief Adds a file to the merge list
     * @param filename: Path to add to "merge_list". Can be relative to the current path or absolute.
     */
    Q_INVOKABLE void addFileToMerge(const QString &filename);


    /**
     * @brief Removes a file from the merge list
     * @param filename: Path to remove from "merge_list". Can be relative to the current path or absolute.
     */
    Q_INVOKABLE void removeFileFromMerge(const QString &filename);


    /**
     * @brief Joins the current path with a folder name and navigates into it
     * @param directory_name: Name of the folder to enter. Can be relative to the current path or absolute.
     */
    Q_INVOKABLE void enterSubdirectory(const QString &directory_name);


    /**
     * @brief Sets the destination directory for the merge. The directory doesn't need to exist yet,
     *        but its parent does. An empty string clears the destination.
     * @param dest_path: Path to the directory the files will be merged into. Can also be a "file:///" url.
     * @returns bool: True/False of success.
     */
    Q_INVOKABLE bool setDestinationPath(const QString& dest_path);


    /**
     * @brief Sets the destination directory to a "Merged" folder inside the current directory.
     *        If "Merged" already has files in it, "Merged (2)", "Merged (3)", etc. is used instead.
     */
    Q_INVOKABLE void useCurrentFolderAsDestination();


    /**
     * @brief Converts a local path into a "file:///" url. Used by QML dialogs.
     * @param path: Local path to convert.
     * @returns QUrl: Url of the local path.
     */
    Q_INVOKABLE QUrl pathToUrl(const QString& path) const;


    /**
     * @brief Sets the naming sequence for the merge
     * @param naming_sequence: New naming sequence string key
     */
    Q_INVOKABLE void setNamingSequence(const QString& naming_sequence);


    /**
     * @brief Sets the "remove sources" flag for the merge
     * @param value: New flag value
     */
    Q_INVOKABLE void setRemoveSources(const bool value);


    /**
     * @brief Sets the "images only" flag for the merge
     * @param value: New flag value. If true, non-image files (like metadata .json files) are skipped.
     */
    Q_INVOKABLE void setImagesOnly(const bool value);


    /**
     * @brief Navigates to the previous entry in the path history
     */
    Q_INVOKABLE void goBack();


    /**
     * @brief Navigates to the next entry in the path history
     */
    Q_INVOKABLE void goForward();


    /**
     * @brief Navigates to the parent directory of the current path
     */
    Q_INVOKABLE void goToParentDirectory();


    /**
     * @brief Refresh the current directory and scan for files
     */
    Q_INVOKABLE void refreshFileList();


    /**
     * @brief Gets the merge order of a file
     * @param filename: Name of the file to check
     * @returns int: 1-based index, or 0 if not in the list
     */
    Q_INVOKABLE int getFileOrder(QString filename);


    /**
     * @brief Sets the path for the filesystem (this is the current path shown in the path bar)
     * @param path: New path as a QString
     * @param update_history: Should the history be updated after navigating to the path
     */
    Q_INVOKABLE void setFilesystemPath(const QString &path, const bool update_history = true);


  signals:
    /**
     * @brief Emitted whenever the current filesystem path changes
     */
    void currentPathChanged();


    /**
     * @brief Emitted whenever a file is added to/removed from the merge list
     */
    void mergeListChanged();


    /**
     * @brief Emitted whenever the merge destination changes (or a new destination was rejected)
     */
    void destinationPathChanged();


    /**
     * @brief Emitted whenever the merge status message changes
     */
    void mergeStatusChanged();
};


#endif // APP_BACKEND_HPP
