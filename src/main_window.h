#pragma once

#include <QMainWindow>
#include <QList>

class QDragEnterEvent;
class QCloseEvent;
class QDropEvent;
class QAction;
class QLabel;
class QPdfDocument;
class QPdfView;
class QSpinBox;
class QStackedWidget;
class QPdfBookmarkModel;
class QTreeView;
class QListWidget;
class QPushButton;
class QTabWidget;
class QLineEdit;
class QToolBar;

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void openDocument(const QString &filePath);
    void updateWindowTitle();
    void updatePageStatus(int pageIndex);
    void changeZoom(qreal factor);
    void loadBookmarks();
    void saveBookmarks();
    void activateTab(int index);
    void closeTab(int index);
    void updateSearch();
    void navigateSearch(int direction);
    void recordRead(const QString &filePath);
    void refreshFrequentFiles();
    void openFrequentFile(const QString &path);
    void removeFrequentFile(const QString &path);
    void renderFrequentPreview(int generation, int row);
    void printDocument();
    void saveReadingPosition(QPdfView *view);
    void restoreReadingPosition(QPdfView *view);

    QPdfDocument *document_ = nullptr;
    QPdfView *viewer_ = nullptr;
    QStackedWidget *centralStack_ = nullptr;
    QTabWidget *documentTabs_ = nullptr;
    QToolBar *readingBar_ = nullptr;
    QListWidget *frequentFiles_ = nullptr;
    QLabel *frequentMessage_ = nullptr;
    QPushButton *clearHistory_ = nullptr;
    QPushButton *toggleFrequent_ = nullptr;
    int previewGeneration_ = 0;
    QSpinBox *pageInput_ = nullptr;
    QLabel *pageTotalLabel_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
    QLineEdit *searchInput_ = nullptr;
    QLabel *searchStatus_ = nullptr;
    QAction *searchPrevious_ = nullptr;
    QAction *searchNext_ = nullptr;
    QAction *matchCase_ = nullptr;
    QAction *printAction_ = nullptr;
    QAction *closeTabAction_ = nullptr;
    QAction *previousPageAction_ = nullptr;
    QAction *nextPageAction_ = nullptr;
    QList<QAction *> zoomActions_;
    QPdfBookmarkModel *outlineModel_ = nullptr;
    QTreeView *outlineView_ = nullptr;
    QLabel *outlineMessage_ = nullptr;
    QListWidget *bookmarks_ = nullptr;
    QPushButton *addBookmark_ = nullptr;
    QPushButton *removeBookmark_ = nullptr;
    QString currentFilePath_;
};
