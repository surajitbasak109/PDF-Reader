#pragma once

#include <QMainWindow>
#include <QList>

class QDragEnterEvent;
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

class MainWindow final : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void openDocument(const QString &filePath);
    void updateWindowTitle();
    void updatePageStatus(int pageIndex);
    void changeZoom(qreal factor);
    void loadBookmarks();
    void saveBookmarks();

    QPdfDocument *document_ = nullptr;
    QPdfView *viewer_ = nullptr;
    QStackedWidget *centralStack_ = nullptr;
    QSpinBox *pageInput_ = nullptr;
    QLabel *pageTotalLabel_ = nullptr;
    QLabel *zoomLabel_ = nullptr;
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
