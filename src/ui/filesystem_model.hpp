#ifndef FILESYSTEM_MODEL
#define FILESYSTEM_MODEL


#include <QAbstractListModel>
#include <QVector>


/**
 * @brief Data for a single file shown in the file explorer.
 */
struct FileItem {
  QString filename;   /** Name of the file (no parent path). */
  QString full_path;  /** Absolute path to the file. */
  QString icon;       /** Icon shown for the file. */
  bool is_dir;        /** Is the file a directory? */
};


/**
 * @brief List model that feeds the files in the current directory to the QML file explorer.
 */
class FilesystemModel : public QAbstractListModel {
  Q_OBJECT


  private:
    QVector<FileItem> _files; /** Files currently shown in the explorer. */


  public:
    /**
     * @brief Roles used to access each FileItem member from QML.
     *        NOTE: Names given to QML are set in roleNames().
     */
    enum Roles {
      FileNameRole = Qt::UserRole + 1,
      FullPathRole,
      IconRole,
      IsDirRole
    };


    /**
     * @brief Constructs an empty model.
     * @param parent: Parent QObject. Default = nullptr
     */
    explicit FilesystemModel(QObject *parent = nullptr);


    /**
     * @brief Gets the number of files in the model.
     * @param parent: Unused, required by QAbstractListModel.
     * @returns int: Number of files.
     */
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;


    /**
     * @brief Gets the data of a file for a given role.
     * @param index: Index of the file in the model.
     * @param role: Which piece of data to get. (See Roles)
     * @returns QVariant: Requested data, or an empty QVariant if the index/role is invalid.
     */
    QVariant data(const QModelIndex &index, int role) const override;


    /**
     * @brief Gets the names used to access each role in QML.
     * @returns QHash<int, QByteArray>: Map of { Role : QML Name }
     */
    QHash<int, QByteArray> roleNames() const override;


    /**
     * @brief Replaces every file in the model.
     * @param files: New list of files.
     */
    void setFiles(QVector<FileItem> files);


    /**
     * @brief Removes every file from the model.
     */
    Q_INVOKABLE void clear();
};


#endif // FILESYSTEM_MODEL
