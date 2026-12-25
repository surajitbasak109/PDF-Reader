#include "main_window.h"

#include <QAction>
#include <QCloseEvent>
#include <QClipboard>
#include <QDockWidget>
#include <QDateTime>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QIcon>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QMimeData>
#include <QMenu>
#include <QMenuBar>
#include <QPdfDocument>
#include <QPdfBookmarkModel>
#include <QPdfPageNavigator>
#include <QPdfSearchModel>
#include <QPdfView>
#include <QGraphicsView>
#include <QGraphicsProxyWidget>
#include <QResizeEvent>
#include <QPainter>
#include <QPageRanges>
#include <QPrintDialog>
#include <QPrinter>
#include <QProgressDialog>
#include <QPointer>
#include <QSignalBlocker>
#include <QSettings>
#include <QPushButton>
#include <QStatusBar>
#include <QStackedWidget>
#include <QSpinBox>
#include <QStyle>
#include <QToolBar>
#include <QShortcut>
#include <QTabWidget>
#include <QTimer>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>

void writeStartupDiagnostic(const char *message);

namespace {
class ReaderSearch;

class DocumentTab final : public QGraphicsView
{
public:
    explicit DocumentTab(QWidget *parent) : QGraphicsView(parent)
    {
        setFrameShape(QFrame::NoFrame);
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setScene(new QGraphicsScene(this));
        proxy = scene()->addWidget(view);
        layoutViewer();
    }

    void turn(int degrees)
    {
        const int page = view->pageNavigator()->currentPage();
        const int hit = view->currentSearchResultIndex();
        angle = (angle + degrees + 360) % 360;
        layoutViewer();
        if (view->searchModel() && hit >= 0 && hit < view->searchModel()->rowCount(QModelIndex())
            && view->searchModel()->resultAtIndex(hit).page() == page)
            view->pageNavigator()->jump(view->searchModel()->resultAtIndex(hit));
        else
            view->pageNavigator()->jump(page, QPointF(), 0);
    }

    QPdfView *const view = new QPdfView;
    ReaderSearch *search = nullptr;
    int angle = 0;

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QGraphicsView::resizeEvent(event);
        if (proxy) layoutViewer();
    }

private:
    void layoutViewer()
    {
        const QSize size = viewport()->size();
        proxy->resize(angle % 180 ? size.transposed() : size);
        proxy->setRotation(angle);
        proxy->setPos(0, 0);
        proxy->setPos(-proxy->sceneBoundingRect().topLeft());
        setSceneRect(QRectF(QPointF(), size));
    }

    QGraphicsProxyWidget *proxy = nullptr;
};

QPdfView *tabViewer(QWidget *widget)
{
    return widget ? static_cast<DocumentTab *>(widget)->view : nullptr;
}

// Keep Qt's original result indices for the viewer's highlight and jump APIs.
class ReaderSearch final : public QPdfSearchModel
{
public:
    explicit ReaderSearch(QObject *parent) : QPdfSearchModel(parent)
    {
        connect(this, &QAbstractItemModel::modelReset, this, &ReaderSearch::resetFilter);
        connect(this, &QAbstractItemModel::rowsInserted, this,
                [this](const QModelIndex &, int first, int) {
            if (first < processed_) resetFilter();
        });
    }

    void resetFilter()
    {
        processed_ = 0;
        matches_.clear();
    }

    int resultCount()
    {
        const int total = rowCount(QModelIndex());
        if (!matchCase) return total;
        const QString query = searchString();
        if (query.isEmpty()) return 0;
        while (processed_ < total) {
            const int first = processed_;
            const int page = resultAtIndex(first).page();
            while (processed_ < total && resultAtIndex(processed_).page() == page)
                ++processed_;

            // PDFium returns hits in text order. Verify alignment before
            // pairing them with literal occurrences in the extracted text.
            const QString text = document()->getAllText(page).text();
            QList<qsizetype> offsets;
            qsizetype pos = 0;
            while ((pos = text.indexOf(query, pos, Qt::CaseInsensitive)) >= 0) {
                offsets.append(pos);
                pos += query.size();
            }
            for (int row = first; row < processed_; ++row) {
                if (offsets.size() == processed_ - first) {
                    if (QStringView(text).mid(offsets.at(row - first), query.size()) == query)
                        matches_.append(row);
                } else {
                    const auto rects = resultAtIndex(row).rectangles();
                    if (rects.isEmpty()) continue;
                    const QPointF start(rects.first().left(), rects.first().center().y());
                    const QPointF end(rects.last().right(), rects.last().center().y());
                    if (document()->getSelection(page, start, end).text() == query)
                        matches_.append(row);
                }
            }
        }
        return int(matches_.size());
    }

    int position(int row) const { return matchCase ? int(matches_.indexOf(row)) : row; }
    int sourceRow(int pos) const { return matchCase ? matches_.at(pos) : pos; }
    bool matchCase = false;
    int currentPosition = -1;

private:
    int processed_ = 0;
    QList<int> matches_;
};

ReaderSearch *tabSearch(QWidget *widget)
{
    auto *tab = static_cast<DocumentTab *>(widget);
    return tab ? tab->search : nullptr;
}

enum class ReaderIcon { ZoomOut, ZoomIn, FitWidth, FitPage, Continuous };

QIcon makeReaderIcon(ReaderIcon icon, const QColor &color)
{
    QPixmap pixmap(24, 24);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    if (icon == ReaderIcon::ZoomOut || icon == ReaderIcon::ZoomIn) {
        painter.drawEllipse(QRectF(3, 3, 13, 13));
        painter.drawLine(QPointF(14, 14), QPointF(21, 21));
        painter.drawLine(QPointF(6, 9.5), QPointF(13, 9.5));
        if (icon == ReaderIcon::ZoomIn)
            painter.drawLine(QPointF(9.5, 6), QPointF(9.5, 13));
    } else {
        painter.drawRect(QRectF(5, 3, 14, 18));
        if (icon == ReaderIcon::FitPage) {
            painter.drawLine(QPointF(8, 7), QPointF(11, 7));
            painter.drawLine(QPointF(8, 7), QPointF(8, 10));
            painter.drawLine(QPointF(16, 17), QPointF(13, 17));
            painter.drawLine(QPointF(16, 17), QPointF(16, 14));
        } else {
            painter.drawLine(QPointF(8, 12), QPointF(16, 12));
            painter.drawLine(QPointF(8, 12), QPointF(10, 10));
            painter.drawLine(QPointF(8, 12), QPointF(10, 14));
            painter.drawLine(QPointF(16, 12), QPointF(14, 10));
            painter.drawLine(QPointF(16, 12), QPointF(14, 14));
            if (icon == ReaderIcon::Continuous) {
                painter.drawLine(QPointF(8, 1), QPointF(16, 1));
                painter.drawLine(QPointF(8, 23), QPointF(16, 23));
            }
        }
    }
    painter.end();
    return QIcon(pixmap);
}
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    writeStartupDiagnostic("MainWindow constructor entered");
    setWindowIcon(QIcon(QStringLiteral(":/icons/pdf-reader.png")));
    setWindowTitle(tr("Paperpicked PDF"));
    resize(1000, 700);
    QSettings settings;
    restoreGeometry(settings.value(QStringLiteral("window/geometry")).toByteArray());

    centralStack_ = new QStackedWidget(this);
    documentTabs_ = new QTabWidget(centralStack_);
    documentTabs_->setTabsClosable(true);
    documentTabs_->setMovable(true);
    auto *home = new QWidget(centralStack_);
    auto *homeLayout = new QVBoxLayout(home);
    homeLayout->setContentsMargins(32, 24, 32, 24);
    auto *heading = new QLabel(tr("Frequently Read"), home);
    QFont headingFont = heading->font();
    headingFont.setPointSize(headingFont.pointSize() + 4);
    headingFont.setBold(true);
    heading->setFont(headingFont);
    frequentMessage_ = new QLabel(home);
    frequentMessage_->setWordWrap(true);
    frequentFiles_ = new QListWidget(home);
    frequentFiles_->setToolTip(tr("Double-click a file to open it"));
    frequentFiles_->setViewMode(QListView::IconMode);
    frequentFiles_->setResizeMode(QListView::Adjust);
    frequentFiles_->setMovement(QListView::Static);
    frequentFiles_->setIconSize(QSize(200, 140));
    frequentFiles_->setGridSize(QSize(230, 185));
    frequentFiles_->setWordWrap(false);
    frequentFiles_->setTextElideMode(Qt::ElideMiddle);
    frequentFiles_->setFrameShape(QFrame::NoFrame);
    homeLayout->addWidget(heading);
    homeLayout->addWidget(frequentMessage_);
    homeLayout->addWidget(frequentFiles_);
    auto *openFromHome = new QPushButton(tr("Open a document…"), home);
    openFromHome->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    auto *homeActions = new QHBoxLayout;
    homeActions->addWidget(openFromHome);
    homeActions->addStretch();
    clearHistory_ = new QPushButton(tr("Clear reading history"), home);
    clearHistory_->setToolTip(tr("Remove files from this overview"));
    homeActions->addWidget(clearHistory_);
    toggleFrequent_ = new QPushButton(home);
    homeActions->addWidget(toggleFrequent_);
    homeLayout->addLayout(homeActions);
    centralStack_->addWidget(home);
    centralStack_->addWidget(documentTabs_);
    setCentralWidget(centralStack_);
    writeStartupDiagnostic("home and central widgets created");
    connect(frequentFiles_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        openFrequentFile(item->data(Qt::UserRole).toString());
    });
    frequentFiles_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(frequentFiles_, &QListWidget::customContextMenuRequested, this, [this](const QPoint &position) {
        QListWidgetItem *item = frequentFiles_->itemAt(position);
        if (!item) return;
        const QString path = item->data(Qt::UserRole).toString();
        QMenu menu(this);
        QAction *open = menu.addAction(tr("Open"));
        QAction *remove = menu.addAction(tr("Remove from frequently read"));
        QAction *chosen = menu.exec(frequentFiles_->viewport()->mapToGlobal(position));
        if (chosen == open) openFrequentFile(path);
        else if (chosen == remove) removeFrequentFile(path);
    });
    connect(clearHistory_, &QPushButton::clicked, this, [this]() {
        if (QMessageBox::question(this, tr("Clear reading history"),
                                  tr("Remove all files from the frequently read overview?")) != QMessageBox::Yes)
            return;
        QSettings settings;
        settings.remove(QStringLiteral("readingHistory/files"));
        refreshFrequentFiles();
    });
    connect(toggleFrequent_, &QPushButton::clicked, this, [this]() {
        QSettings settings;
        const bool visible = settings.value(QStringLiteral("readingHistory/showFrequentlyRead"), true).toBool();
        settings.setValue(QStringLiteral("readingHistory/showFrequentlyRead"), !visible);
        refreshFrequentFiles();
    });
    refreshFrequentFiles();
    connect(documentTabs_, &QTabWidget::currentChanged, this, &MainWindow::activateTab);
    connect(documentTabs_, &QTabWidget::tabCloseRequested, this, &MainWindow::closeTab);

    auto *sidebar = new QDockWidget(tr("Navigation"), this);
    sidebar->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    auto *tabs = new QTabWidget(sidebar);
    sidebar->setObjectName(QStringLiteral("navigationDock"));
    tabs->setObjectName(QStringLiteral("navigationTabs"));
    auto *outlinePanel = new QWidget(tabs);
    auto *outlineLayout = new QVBoxLayout(outlinePanel);
    outlineMessage_ = new QLabel(tr("Open a PDF to see its outline."), outlinePanel);
    outlineMessage_->setWordWrap(true);
    outlineView_ = new QTreeView(outlinePanel);
    outlineView_->setHeaderHidden(true);
    outlineModel_ = new QPdfBookmarkModel(this);
    outlineView_->setModel(outlineModel_);
    outlineLayout->addWidget(outlineMessage_);
    outlineLayout->addWidget(outlineView_);
    tabs->addTab(outlinePanel, tr("Outline"));

    auto *bookmarkPanel = new QWidget(tabs);
    auto *bookmarkLayout = new QVBoxLayout(bookmarkPanel);
    bookmarks_ = new QListWidget(bookmarkPanel);
    addBookmark_ = new QPushButton(tr("Bookmark current page"), bookmarkPanel);
    removeBookmark_ = new QPushButton(tr("Remove selected bookmark"), bookmarkPanel);
    addBookmark_->setEnabled(false);
    removeBookmark_->setEnabled(false);
    bookmarkLayout->addWidget(bookmarks_);
    bookmarkLayout->addWidget(addBookmark_);
    bookmarkLayout->addWidget(removeBookmark_);
    tabs->addTab(bookmarkPanel, tr("Bookmarks"));
    sidebar->setWidget(tabs);
    addDockWidget(Qt::RightDockWidgetArea, sidebar);
    tabs->setTabText(1, tr("Bookarms"));
    resizeDocks({sidebar}, {240}, Qt::Horizontal);
    writeStartupDiagnostic("navigation dock created");

    connect(outlineView_, &QTreeView::activated, this, [this](const QModelIndex &index) {
        const int page = index.data(int(QPdfBookmarkModel::Role::Page)).toInt();
        if (document_ && page >= 0 && page < document_->pageCount())
            viewer_->pageNavigator()->jump(page,
                index.data(int(QPdfBookmarkModel::Role::Location)).toPointF(),
                index.data(int(QPdfBookmarkModel::Role::Zoom)).toReal());
    });
    connect(bookmarks_, &QListWidget::itemActivated, this, [this](QListWidgetItem *item) {
        const int page = item->data(Qt::UserRole).toInt();
        if (document_ && page >= 0 && page < document_->pageCount())
            viewer_->pageNavigator()->jump(page, QPointF(), 0);
    });
    connect(bookmarks_, &QListWidget::currentRowChanged, this, [this](int row) {
        removeBookmark_->setEnabled(row >= 0);
    });
    connect(addBookmark_, &QPushButton::clicked, this, [this]() {
        if (!document_ || document_->pageCount() == 0)
            return;
        const int page = viewer_->pageNavigator()->currentPage();
        for (int i = 0; i < bookmarks_->count(); ++i)
            if (bookmarks_->item(i)->data(Qt::UserRole).toInt() == page)
                return;
        auto *item = new QListWidgetItem(tr("Page %1").arg(document_->pageLabel(page)), bookmarks_);
        item->setData(Qt::UserRole, page);
        saveBookmarks();
    });
    connect(removeBookmark_, &QPushButton::clicked, this, [this]() {
        delete bookmarks_->takeItem(bookmarks_->currentRow());
        saveBookmarks();
    });

    QMenu *fileMenu = menuBar()->addMenu(tr("&File"));
    QAction *openAction = fileMenu->addAction(tr("&Open…"));
    openAction->setShortcut(QKeySequence::Open);
    connect(openAction, &QAction::triggered, this, [this]() {
        const QStringList filePaths = QFileDialog::getOpenFileNames(
            this, tr("Open PDFs"), QString(), tr("PDF documents (*.pdf);;All files (*)"));
        for (const QString &filePath : filePaths)
            openDocument(filePath);
    });
    connect(openFromHome, &QPushButton::clicked, openAction, &QAction::trigger);
    QMenu *recentMenu = fileMenu->addMenu(tr("Recent documents"));
    connect(recentMenu, &QMenu::aboutToShow, this, [this, recentMenu]() {
        recentMenu->clear();
        const QVariantList history = QSettings().value(QStringLiteral("readingHistory/files")).toList();
        int shown = 0;
        for (const QVariant &value : history) {
            const QString path = value.toMap().value(QStringLiteral("path")).toString();
            if (path.isEmpty()) continue;
            const QFileInfo info(path);
            QString label = tr("%1 — %2").arg(info.fileName(), QDir::toNativeSeparators(info.absolutePath()));
            if (!info.exists()) label += tr(" (file not found)");
            label.replace(QLatin1Char('&'), QStringLiteral("&&"));
            QAction *action = recentMenu->addAction(label);
            action->setToolTip(QDir::toNativeSeparators(path));
            connect(action, &QAction::triggered, this, [this, path]() { openFrequentFile(path); });
            if (++shown == 10) break;
        }
        if (shown == 0) {
            QAction *empty = recentMenu->addAction(tr("No recent documents"));
            empty->setEnabled(false);
        }
    });
    printAction_ = fileMenu->addAction(tr("&Print…"));
    printAction_->setShortcut(QKeySequence::Print);
    printAction_->setToolTip(tr("Print the current PDF"));
    printAction_->setEnabled(false);
    QPixmap printIcon(24, 24);
    printIcon.fill(Qt::transparent);
    {
        QPainter painter(&printIcon);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setPen(QPen(palette().color(QPalette::WindowText), 1.5));
        painter.drawRect(QRectF(6, 2, 12, 6));
        painter.drawRoundedRect(QRectF(3, 8, 18, 11), 2, 2);
        painter.drawRect(QRectF(6, 15, 12, 7));
        painter.drawLine(QPointF(8, 18), QPointF(16, 18));
    }
    printAction_->setIcon(QIcon(printIcon));
    connect(printAction_, &QAction::triggered, this, &MainWindow::printDocument);
    closeTabAction_ = fileMenu->addAction(tr("&Close tab"));
    closeTabAction_->setShortcut(QKeySequence::Close);
    closeTabAction_->setEnabled(false);
    connect(closeTabAction_, &QAction::triggered, this, [this]() {
        closeTab(documentTabs_->currentIndex());
    });
    fileMenu->addSeparator();
    QAction *exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    QToolBar *fileBar = addToolBar(tr("File"));
    fileBar->setMovable(false);
    openAction->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    openAction->setToolTip(tr("Open PDF"));
    fileBar->addAction(openAction);
    fileBar->addAction(printAction_);
    readingBar_ = addToolBar(tr("Reading"));
    QToolBar *navigationBar = readingBar_;
    navigationBar->setMovable(false);
    navigationBar->hide();
    writeStartupDiagnostic("menus and toolbars created");
    previousPageAction_ = navigationBar->addAction(tr("Previous page"));
    previousPageAction_->setIcon(style()->standardIcon(QStyle::SP_ArrowLeft));
    previousPageAction_->setShortcut(QKeySequence(Qt::Key_PageUp));
    previousPageAction_->setToolTip(tr("Go to the previous page"));
    nextPageAction_ = navigationBar->addAction(tr("Next page"));
    nextPageAction_->setIcon(style()->standardIcon(QStyle::SP_ArrowRight));
    nextPageAction_->setShortcut(QKeySequence(Qt::Key_PageDown));
    nextPageAction_->setToolTip(tr("Go to the next page"));
    pageInput_ = new QSpinBox(navigationBar);
    pageInput_->setToolTip(tr("Current page"));
    pageInput_->setRange(1, 1);
    pageInput_->setEnabled(false);
    navigationBar->addWidget(pageInput_);
    pageTotalLabel_ = new QLabel(tr(" of 0 "), navigationBar);
    navigationBar->addWidget(pageTotalLabel_);
    zoomLabel_ = new QLabel(tr("—"), navigationBar);
    zoomLabel_->setToolTip(tr("Zoom percentage"));
    navigationBar->addWidget(zoomLabel_);

    navigationBar->addSeparator();
    QAction *zoomOutAction = navigationBar->addAction(tr("Zoom out"));
    zoomOutAction->setIcon(makeReaderIcon(ReaderIcon::ZoomOut, palette().color(QPalette::WindowText)));
    zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    zoomOutAction->setToolTip(tr("Zoom out"));
    QAction *zoomInAction = navigationBar->addAction(tr("Zoom in"));
    zoomInAction->setIcon(makeReaderIcon(ReaderIcon::ZoomIn, palette().color(QPalette::WindowText)));
    zoomInAction->setShortcut(QKeySequence::ZoomIn);
    zoomInAction->setToolTip(tr("Zoom in"));
    QAction *fitWidthAction = navigationBar->addAction(tr("Fit width"));
    fitWidthAction->setIcon(makeReaderIcon(ReaderIcon::FitWidth, palette().color(QPalette::WindowText)));
    fitWidthAction->setToolTip(tr("Fit page width to the window"));
    QAction *fitPageAction = navigationBar->addAction(tr("Fit page"));
    fitPageAction->setIcon(makeReaderIcon(ReaderIcon::FitPage, palette().color(QPalette::WindowText)));
    fitPageAction->setToolTip(tr("Fit the whole page in the window"));
    QAction *continuousAction = navigationBar->addAction(tr("Fit width and continuous"));
    continuousAction->setIcon(makeReaderIcon(ReaderIcon::Continuous, palette().color(QPalette::WindowText)));
    continuousAction->setToolTip(tr("Fit width and scroll continuously"));
    zoomActions_ = {zoomOutAction, zoomInAction, fitWidthAction, fitPageAction, continuousAction};

    QMenu *viewMenu = menuBar()->addMenu(tr("&View"));
    QAction *sidebarAction = sidebar->toggleViewAction();
    sidebarAction->setText(tr("Navigation sidebar"));
    viewMenu->addAction(sidebarAction);
    viewMenu->addSeparator();
    viewMenu->addAction(zoomInAction);
    viewMenu->addAction(zoomOutAction);
    viewMenu->addSeparator();
    viewMenu->addAction(fitWidthAction);
    viewMenu->addAction(continuousAction);
    viewMenu->addAction(fitPageAction);
    viewMenu->addSeparator();
    for (int degrees : {-90, 90}) {
        const QString title = degrees < 0 ? tr("Rotate left") : tr("Rotate right");
        QPixmap icon(24, 24);
        icon.fill(Qt::transparent);
        QPainter pen(&icon);
        pen.setRenderHint(QPainter::Antialiasing);
        pen.setPen(QPen(palette().color(QPalette::WindowText), 1.8, Qt::SolidLine, Qt::RoundCap));
        if (degrees < 0) {
            pen.translate(24, 0);
            pen.scale(-1, 1);
        }
        pen.drawArc(QRectF(4, 5, 16, 16), 30 * 16, 290 * 16);
        pen.drawLine(19, 9, 19, 3);
        pen.drawLine(19, 9, 13, 9);
        pen.end();
        auto *action = navigationBar->addAction(QIcon(icon), title);
        action->setToolTip(title);
        action->setShortcut(QKeySequence(degrees < 0 ? "Ctrl+Shift+L" : "Ctrl+Shift+R"));
        viewMenu->addAction(action);
        zoomActions_.append(action);
        connect(action, &QAction::triggered, this, [this, degrees]() {
            if (auto *tab = static_cast<DocumentTab *>(documentTabs_->currentWidget()))
                tab->turn(degrees);
        });
    }

    connect(previousPageAction_, &QAction::triggered, this, [this]() {
        if (document_ && viewer_->pageNavigator()->currentPage() > 0)
            viewer_->pageNavigator()->jump(viewer_->pageNavigator()->currentPage() - 1, QPointF(), 0);
    });
    connect(nextPageAction_, &QAction::triggered, this, [this]() {
        if (document_ && viewer_->pageNavigator()->currentPage() + 1 < document_->pageCount())
            viewer_->pageNavigator()->jump(viewer_->pageNavigator()->currentPage() + 1, QPointF(), 0);
    });
    connect(pageInput_, qOverload<int>(&QSpinBox::valueChanged), this, [this](int page) {
        if (document_)
            viewer_->pageNavigator()->jump(page - 1, QPointF(), 0);
    });
    connect(zoomInAction, &QAction::triggered, this, [this]() { changeZoom(1.2); });
    connect(zoomOutAction, &QAction::triggered, this, [this]() { changeZoom(1.0 / 1.2); });
    connect(fitWidthAction, &QAction::triggered, this, [this]() {
        viewer_->setZoomMode(QPdfView::ZoomMode::FitToWidth);
    });
    connect(fitPageAction, &QAction::triggered, this, [this]() {
        viewer_->setPageMode(QPdfView::PageMode::SinglePage);
        viewer_->setZoomMode(QPdfView::ZoomMode::FitInView);
    });
    connect(continuousAction, &QAction::triggered, this, [this]() {
        viewer_->setPageMode(QPdfView::PageMode::MultiPage);
        viewer_->setZoomMode(QPdfView::ZoomMode::FitToWidth);
    });
    navigationBar->addSeparator();
    searchInput_ = new QLineEdit(navigationBar);
    searchInput_->setPlaceholderText(tr("Find in document"));
    searchInput_->setToolTip(tr("Find text in the current PDF"));
    searchInput_->setClearButtonEnabled(true);
    searchInput_->setEnabled(false);
    navigationBar->addWidget(searchInput_);
    searchPrevious_ = navigationBar->addAction(style()->standardIcon(QStyle::SP_ArrowLeft), tr("Previous result"));
    searchPrevious_->setToolTip(tr("Previous search result"));
    searchNext_ = navigationBar->addAction(style()->standardIcon(QStyle::SP_ArrowRight), tr("Next result"));
    searchNext_->setToolTip(tr("Next search result"));
    matchCase_ = navigationBar->addAction(tr("Aa"));
    matchCase_->setCheckable(true);
    matchCase_->setToolTip(tr("Match case"));
    connect(matchCase_, &QAction::triggered, this, [this](bool enabled) {
        if (!viewer_) return;
        auto *model = tabSearch(documentTabs_->currentWidget());
        model->matchCase = enabled;
        model->currentPosition = -1;
        model->resetFilter();
        viewer_->setCurrentSearchResultIndex(-1);
        viewer_->setSearchModel(enabled ? nullptr : model);
        updateSearch();
    });
    searchStatus_ = new QLabel(navigationBar);
    navigationBar->addWidget(searchStatus_);
    searchPrevious_->setEnabled(false);
    searchNext_->setEnabled(false);
    connect(searchInput_, &QLineEdit::textChanged, this, [this](const QString &text) {
        if (viewer_) {
            viewer_->setCurrentSearchResultIndex(-1);
            auto *model = tabSearch(documentTabs_->currentWidget());
            model->currentPosition = -1;
            model->resetFilter();
            model->setSearchString(text);
            updateSearch();
        }
    });
    connect(searchInput_, &QLineEdit::returnPressed, this, [this]() { navigateSearch(1); });
    connect(searchPrevious_, &QAction::triggered, this, [this]() { navigateSearch(-1); });
    connect(searchNext_, &QAction::triggered, this, [this]() { navigateSearch(1); });
    auto *findShortcut = new QShortcut(QKeySequence::Find, this);
    connect(findShortcut, &QShortcut::activated, this, [this]() {
        if (viewer_) { searchInput_->setFocus(); searchInput_->selectAll(); }
    });
    previousPageAction_->setEnabled(false);
    nextPageAction_->setEnabled(false);
    for (QAction *action : zoomActions_)
        action->setEnabled(false);

    statusBar()->showMessage(tr("Ready"));
    setAcceptDrops(true);
}

void MainWindow::openDocument(const QString &filePath)
{
    qInfo().noquote() << "PDF load started:" << QFileInfo(filePath).fileName();
    auto *candidate = new QPdfDocument(this);
    QPdfDocument::Error error = candidate->load(filePath);
    qInfo().noquote() << "PDF load result:" << QFileInfo(filePath).fileName()
                      << "error=" << static_cast<int>(error)
                      << "pages=" << candidate->pageCount();

    while (error == QPdfDocument::Error::IncorrectPassword) {
        bool accepted = false;
        const QString password = QInputDialog::getText(
            this, tr("Password Required"), tr("Enter the password for this PDF:"),
            QLineEdit::Password, QString(), &accepted);
        if (!accepted) {
            candidate->deleteLater();
            return;
        }
        candidate->setPassword(password);
        error = candidate->load(filePath);
    }

    if (error != QPdfDocument::Error::None) {
        qWarning().noquote() << "PDF load failed:" << QFileInfo(filePath).fileName()
                             << "error=" << static_cast<int>(error);
        QString reason;
        switch (error) {
        case QPdfDocument::Error::FileNotFound:
            reason = tr("The file could not be found.");
            break;
        case QPdfDocument::Error::InvalidFileFormat:
            reason = tr("This file is not a valid or supported PDF.");
            break;
        case QPdfDocument::Error::IncorrectPassword:
            reason = tr("The password was not accepted.");
            break;
        case QPdfDocument::Error::UnsupportedSecurityScheme:
            reason = tr("This PDF uses an encryption method that Qt PDF cannot open.");
            break;
        default:
            reason = tr("The PDF could not be loaded (error code %1).")
                         .arg(static_cast<int>(error));
            break;
        }
        candidate->deleteLater();
        QMessageBox::critical(this, tr("Could Not Open PDF"),
                              tr("Could not open %1.\n\n%2")
                                  .arg(QFileInfo(filePath).fileName(), reason));
        return;
    }

    auto *tab = new DocumentTab(documentTabs_);
    auto *view = tab->view;
    auto *scrollbarsVisible = new bool(false);
    view->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(view, &QWidget::customContextMenuRequested, this, [this, view, scrollbarsVisible](const QPoint &position) {
        QMenu menu(this);
        QAction *copy = menu.addAction(tr("Copy Selection"));
        copy->setShortcut(QKeySequence::Copy);
        copy->setEnabled(false);
        auto *selection = menu.addMenu(tr("Selection"));
        selection->addAction(tr("Select All"))->setEnabled(false);
        const int page = view->pageNavigator()->currentPage();
        QAction *add = menu.addAction(tr("Add page %1 to Bookarms").arg(page + 1));
        add->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
        connect(add, &QAction::triggered, this, [this, view, page]() {
            if (viewer_ != view || !document_) return;
            for (int i = 0; i < bookmarks_->count(); ++i)
                if (bookmarks_->item(i)->data(Qt::UserRole).toInt() == page) return;
            auto *item = new QListWidgetItem(tr("Page %1").arg(document_->pageLabel(page)), bookmarks_);
            item->setData(Qt::UserRole, page);
            saveBookmarks();
        });
        QAction *showBookarms = menu.addAction(tr("Show Bookarms"));
        connect(showBookarms, &QAction::triggered, this, [this]() {
            if (auto *dock = findChild<QDockWidget *>(QStringLiteral("navigationDock"))) {
                dock->show();
                if (auto *tabs = dock->findChild<QTabWidget *>(QStringLiteral("navigationTabs")))
                    tabs->setCurrentIndex(1);
            }
        });
        QAction *showOutline = menu.addAction(tr("Show PDF Outline"));
        connect(showOutline, &QAction::triggered, this, [this]() {
            if (auto *dock = findChild<QDockWidget *>(QStringLiteral("navigationDock"))) {
                dock->show();
                if (auto *tabs = dock->findChild<QTabWidget *>(QStringLiteral("navigationTabs")))
                    tabs->setCurrentIndex(0);
            }
        });
        QAction *scrollbars = menu.addAction(*scrollbarsVisible ? tr("Hide Scrollbars") : tr("Show Scrollbars"));
        scrollbars->setCheckable(true);
        scrollbars->setChecked(*scrollbarsVisible);
        connect(scrollbars, &QAction::triggered, this, [view, scrollbarsVisible](bool checked) {
            *scrollbarsVisible = checked;
            view->setHorizontalScrollBarPolicy(checked ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
            view->setVerticalScrollBarPolicy(checked ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
        });
        menu.addSeparator();
        auto *annotations = menu.addMenu(tr("Edit Annotations"));
        annotations->addAction(tr("Create Annotation Under Cursor"))->setEnabled(false);
        annotations->addAction(tr("Delete Annotation"))->setEnabled(false);
        annotations->addAction(tr("Save Annotations to existing PDF"))->setEnabled(false);
        menu.exec(view->mapToGlobal(position));
    });
    candidate->setParent(view);
    view->setProperty("filePath", QFileInfo(filePath).absoluteFilePath());
    view->setPageMode(QPdfView::PageMode::MultiPage);
    view->setDocument(candidate);
    auto *search = new ReaderSearch(view);
    tab->search = search;
    search->setDocument(candidate);
    view->setSearchModel(search);
    view->setCurrentSearchResultIndex(-1);
    connect(search, &QAbstractItemModel::rowsInserted, this, [this, view]() {
        if (viewer_ == view) updateSearch();
    });
    connect(search, &QAbstractItemModel::modelReset, this, [this, view]() {
        if (viewer_ == view) updateSearch();
    });
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    connect(search, &QPdfSearchModel::statusChanged, this, [this, view]() {
        if (viewer_ == view) updateSearch();
    });
#endif
    view->setZoomMode(QPdfView::ZoomMode::FitInView);
    connect(view->pageNavigator(), &QPdfPageNavigator::currentPageChanged, this,
            [this, view](int page) { if (view == viewer_) updatePageStatus(page); });
    connect(view, &QPdfView::zoomFactorChanged, this, [this, view](qreal factor) {
        if (view == viewer_) zoomLabel_->setText(tr("(%1%)").arg(qRound(factor * 100)));
    });
    const int index = documentTabs_->addTab(tab, QFileInfo(filePath).fileName());
    documentTabs_->setTabToolTip(index, QFileInfo(filePath).absoluteFilePath());
    documentTabs_->setCurrentIndex(index);
    activateTab(index);
    restoreReadingPosition(view);
    recordRead(filePath);
    qInfo().noquote() << "PDF viewer attached:" << QFileInfo(filePath).fileName()
                      << "pages=" << candidate->pageCount();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    for (int i = 0; i < documentTabs_->count(); ++i) {
        auto *view = tabViewer(documentTabs_->widget(i));
        if (view != viewer_) saveReadingPosition(view);
    }
    saveReadingPosition(viewer_);
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    QMainWindow::closeEvent(event);
}

void MainWindow::closeTab(int index)
{
    QWidget *page = documentTabs_->widget(index);
    if (!page) return;
    saveReadingPosition(tabViewer(page));
    documentTabs_->removeTab(index);
    page->deleteLater();
}

void MainWindow::saveReadingPosition(QPdfView *view)
{
    if (!view || !view->document() || view->document()->pageCount() == 0) return;
    const QFileInfo info(view->property("filePath").toString());
    QString path = info.canonicalFilePath();
    if (path.isEmpty()) path = QDir::cleanPath(info.absoluteFilePath());
    QSettings settings;
    QVariantList positions = settings.value(QStringLiteral("readingPositions/files")).toList();
    for (int i = positions.size() - 1; i >= 0; --i) {
        const QString savedPath = positions.at(i).toMap().value(QStringLiteral("path")).toString();
#ifdef Q_OS_WIN
        const bool matches = QString::compare(path, savedPath, Qt::CaseInsensitive) == 0;
#else
        const bool matches = path == savedPath;
#endif
        if (matches) positions.removeAt(i);
    }
    QVariantMap entry;
    entry.insert(QStringLiteral("path"), path);
    entry.insert(QStringLiteral("page"), view->pageNavigator()->currentPage());
    entry.insert(QStringLiteral("zoom"), view->zoomFactor());
    entry.insert(QStringLiteral("zoomMode"), static_cast<int>(view->zoomMode()));
    entry.insert(QStringLiteral("pageMode"), static_cast<int>(view->pageMode()));
    positions.prepend(entry);
    while (positions.size() > 100) positions.removeLast();
    settings.setValue(QStringLiteral("readingPositions/files"), positions);
}

void MainWindow::restoreReadingPosition(QPdfView *view)
{
    if (!view || !view->document() || view->document()->pageCount() <= 0) return;
    const QFileInfo info(view->property("filePath").toString());
    QString path = info.canonicalFilePath();
    if (path.isEmpty()) path = QDir::cleanPath(info.absoluteFilePath());
    const QVariantList positions = QSettings().value(QStringLiteral("readingPositions/files")).toList();
    for (const QVariant &value : positions) {
        const QVariantMap entry = value.toMap();
        const QString savedPath = entry.value(QStringLiteral("path")).toString();
#ifdef Q_OS_WIN
        if (QString::compare(path, savedPath, Qt::CaseInsensitive) != 0) continue;
#else
        if (path != savedPath) continue;
#endif
        const int page = qBound(0, entry.value(QStringLiteral("page")).toInt(), view->document()->pageCount() - 1);
        const int pageMode = entry.value(QStringLiteral("pageMode")).toInt();
        const int zoomMode = entry.value(QStringLiteral("zoomMode")).toInt();
        const qreal zoom = entry.value(QStringLiteral("zoom"), 1.0).toDouble();
        if (pageMode >= 0 && pageMode <= 1)
            view->setPageMode(static_cast<QPdfView::PageMode>(pageMode));
        if (zoomMode >= 0 && zoomMode <= 2)
            view->setZoomMode(static_cast<QPdfView::ZoomMode>(zoomMode));
        if (view->zoomMode() == QPdfView::ZoomMode::Custom && qIsFinite(zoom))
            view->setZoomFactor(qBound<qreal>(0.1, zoom, 5.0));
        QTimer::singleShot(0, view, [view, page]() {
            view->pageNavigator()->jump(page, QPointF(), 0);
        });
        return;
    }
}

void MainWindow::activateTab(int index)
{
    viewer_ = tabViewer(documentTabs_->widget(index));
    document_ = viewer_ ? viewer_->document() : nullptr;
    currentFilePath_ = viewer_ ? viewer_->property("filePath").toString() : QString();
    outlineModel_->setDocument(document_);
    outlineMessage_->setText(document_ ? tr("This PDF has no outline.") : tr("Open a PDF to see its outline."));
    outlineMessage_->setVisible(!document_ || outlineModel_->rowCount() == 0);
    bookmarks_->clear();
    const int count = document_ ? document_->pageCount() : 0;
    printAction_->setEnabled(count > 0);
    closeTabAction_->setEnabled(viewer_ != nullptr);
    if (document_) loadBookmarks();
    addBookmark_->setEnabled(count > 0);
    pageInput_->setEnabled(count > 0);
    {
        const QSignalBlocker blocker(pageInput_);
        pageInput_->setRange(1, qMax(1, count));
        pageInput_->setValue(viewer_ ? qBound(1, viewer_->pageNavigator()->currentPage() + 1, qMax(1, count)) : 1);
    }
    pageTotalLabel_->setText(tr(" of %1 ").arg(count));
    previousPageAction_->setEnabled(false);
    nextPageAction_->setEnabled(false);
    for (QAction *action : zoomActions_) action->setEnabled(count > 0);
    zoomLabel_->setText(viewer_ ? tr("(%1%)").arg(qRound(viewer_->zoomFactor() * 100)) : tr("—"));
    {
        const QSignalBlocker blocker(searchInput_);
        auto *model = viewer_ ? tabSearch(documentTabs_->currentWidget()) : nullptr;
        searchInput_->setText(model ? model->searchString() : QString());
    }
    searchInput_->setEnabled(viewer_ != nullptr);
    matchCase_->setEnabled(viewer_ != nullptr);
    auto *activeSearch = viewer_ ? tabSearch(documentTabs_->currentWidget()) : nullptr;
    matchCase_->setChecked(activeSearch && activeSearch->matchCase);
    updateSearch();
    if (viewer_ && count > 0) updatePageStatus(viewer_->pageNavigator()->currentPage());
    centralStack_->setCurrentIndex(viewer_ ? 1 : 0);
    readingBar_->setVisible(viewer_ != nullptr);
    if (!viewer_) refreshFrequentFiles();
    statusBar()->showMessage(document_ ? tr("%1 pages").arg(count) : tr("Ready"));
    updateWindowTitle();
    writeStartupDiagnostic("MainWindow constructor completed");
}

void MainWindow::recordRead(const QString &filePath)
{
    const QFileInfo info(filePath);
    QString path = info.canonicalFilePath();
    if (path.isEmpty()) path = QDir::cleanPath(info.absoluteFilePath());
    QSettings settings;
    QVariantList history = settings.value(QStringLiteral("readingHistory/files")).toList();
    QVariantMap entry;
    for (int i = 0; i < history.size(); ++i) {
        const QVariantMap existing = history.at(i).toMap();
#ifdef Q_OS_WIN
        const bool samePath = QString::compare(existing.value(QStringLiteral("path")).toString(), path, Qt::CaseInsensitive) == 0;
#else
        const bool samePath = existing.value(QStringLiteral("path")).toString() == path;
#endif
        if (samePath) { entry = existing; history.removeAt(i); break; }
    }
    entry.insert(QStringLiteral("path"), path);
    entry.insert(QStringLiteral("count"), entry.value(QStringLiteral("count")).toLongLong() + 1);
    entry.insert(QStringLiteral("lastOpened"), QDateTime::currentMSecsSinceEpoch());
    history.prepend(entry);
    while (history.size() > 100) history.removeLast();
    settings.setValue(QStringLiteral("readingHistory/files"), history);
}

void MainWindow::refreshFrequentFiles()
{
    const int generation = ++previewGeneration_;
    frequentFiles_->clear();
    QSettings settings;
    QVariantList history = settings.value(QStringLiteral("readingHistory/files")).toList();
    const bool showFrequentlyRead = settings.value(QStringLiteral("readingHistory/showFrequentlyRead"), true).toBool();
    toggleFrequent_->setText(showFrequentlyRead ? tr("Hide frequently read") : tr("Show frequently read"));
    toggleFrequent_->setToolTip(showFrequentlyRead ? tr("Hide the frequently read overview")
                                                   : tr("Show the frequently read overview"));
    clearHistory_->setEnabled(!history.isEmpty());
    if (!showFrequentlyRead) {
        frequentMessage_->setText(tr("Frequently read is hidden."));
        frequentFiles_->hide();
        return;
    }
    std::sort(history.begin(), history.end(), [](const QVariant &a, const QVariant &b) {
        const QVariantMap left = a.toMap(), right = b.toMap();
        const qlonglong leftCount = left.value(QStringLiteral("count")).toLongLong();
        const qlonglong rightCount = right.value(QStringLiteral("count")).toLongLong();
        if (leftCount != rightCount) return leftCount > rightCount;
        return left.value(QStringLiteral("lastOpened")).toLongLong() > right.value(QStringLiteral("lastOpened")).toLongLong();
    });
    for (const QVariant &value : history) {
        const QVariantMap entry = value.toMap();
        const QString path = entry.value(QStringLiteral("path")).toString();
        if (path.isEmpty()) continue;
        const QFileInfo info(path);
        auto *item = new QListWidgetItem(info.fileName(), frequentFiles_);
        item->setData(Qt::UserRole, path);
        item->setToolTip(info.exists() ? QDir::toNativeSeparators(path)
                                      : tr("File not found: %1").arg(QDir::toNativeSeparators(path)));
        QPixmap placeholder(200, 140);
        placeholder.fill(QColor(235, 235, 235));
        QPainter painter(&placeholder);
        painter.setPen(QColor(120, 120, 120));
        painter.drawRect(0, 0, 199, 139);
        painter.drawText(placeholder.rect().adjusted(8, 8, -8, -8), Qt::AlignCenter | Qt::TextWordWrap,
                         info.exists() ? tr("Preview unavailable") : tr("File not found"));
        painter.end();
        item->setIcon(QIcon(placeholder));
        if (frequentFiles_->count() == 20) break;
    }
    frequentMessage_->setText(frequentFiles_->count() == 0
        ? tr("Open a PDF to start building your reading list.")
        : tr("Double-click a file to open it, or right-click to remove it from the overview."));
    frequentFiles_->setVisible(frequentFiles_->count() > 0);
    if (frequentFiles_->count() > 0)
        QTimer::singleShot(0, this, [this, generation]() { renderFrequentPreview(generation, 0); });
}

void MainWindow::openFrequentFile(const QString &path)
{
    if (!QFileInfo::exists(path)) {
        if (QMessageBox::question(this, tr("File not found"),
                                  tr("This file could not be found:\n%1\n\nRemove it from frequently read?")
                                      .arg(QDir::toNativeSeparators(path))) == QMessageBox::Yes)
            removeFrequentFile(path);
        return;
    }
    openDocument(path);
}

void MainWindow::removeFrequentFile(const QString &path)
{
    QSettings settings;
    QVariantList history = settings.value(QStringLiteral("readingHistory/files")).toList();
    for (int i = history.size() - 1; i >= 0; --i) {
        const QString savedPath = history.at(i).toMap().value(QStringLiteral("path")).toString();
#ifdef Q_OS_WIN
        const bool matches = QString::compare(path, savedPath, Qt::CaseInsensitive) == 0;
#else
        const bool matches = path == savedPath;
#endif
        if (matches) history.removeAt(i);
    }
    settings.setValue(QStringLiteral("readingHistory/files"), history);
    refreshFrequentFiles();
}

void MainWindow::renderFrequentPreview(int generation, int row)
{
    if (generation != previewGeneration_ || centralStack_->currentIndex() != 0 || row >= frequentFiles_->count())
        return;
    QListWidgetItem *item = frequentFiles_->item(row);
    const QString path = item->data(Qt::UserRole).toString();
    QPdfDocument preview(this);
    if (preview.load(path) == QPdfDocument::Error::None && preview.pageCount() > 0) {
        const QSizeF pageSize = preview.pagePointSize(0);
        if (pageSize.width() > 0 && pageSize.height() > 0) {
            const int height = qRound(qBound<qreal>(1.0, 200.0 * pageSize.height() / pageSize.width(), 1024.0));
            const QImage page = preview.render(0, QSize(200, height));
            if (!page.isNull()) {
                QPixmap thumbnail(200, 140);
                thumbnail.fill(Qt::white);
                QPainter painter(&thumbnail);
                painter.drawImage(QPoint(0, 0), page);
                painter.setPen(QColor(120, 120, 120));
                painter.drawRect(0, 0, 199, 139);
                painter.end();
                item->setIcon(QIcon(thumbnail));
            }
        }
    }
    QTimer::singleShot(0, this, [this, generation, row]() { renderFrequentPreview(generation, row + 1); });
}

void MainWindow::updateSearch()
{
    if (!viewer_ || searchInput_->text().isEmpty()) {
        searchStatus_->clear();
        searchPrevious_->setEnabled(false);
        searchNext_->setEnabled(false);
        return;
    }
    auto *model = tabSearch(documentTabs_->currentWidget());
    const int count = model->resultCount();
    searchPrevious_->setEnabled(count > 0);
    searchNext_->setEnabled(count > 0);
#if QT_VERSION >= QT_VERSION_CHECK(6, 12, 0)
    if (model->status() == QPdfSearchModel::Status::Searching) {
        searchStatus_->setText(tr("Searching… (%1)").arg(count));
        return;
    }
#endif
    const int current = model->matchCase ? model->currentPosition
                                         : model->position(viewer_->currentSearchResultIndex());
    searchStatus_->setText(count == 0 ? tr("No results")
        : current >= 0 && current < count ? tr("%1 / %2").arg(current + 1).arg(count)
                                          : tr("%1 results").arg(count));
}

void MainWindow::navigateSearch(int direction)
{
    if (!viewer_) return;
    auto *model = tabSearch(documentTabs_->currentWidget());
    const int count = model->resultCount();
    if (count == 0) return;
    const int current = model->matchCase ? model->currentPosition
                                         : model->position(viewer_->currentSearchResultIndex());
    const int next = current < 0 || current >= count ? (direction > 0 ? 0 : count - 1)
                                                     : (current + direction + count) % count;
    const int row = model->sourceRow(next);
    model->currentPosition = next;
    if (!model->matchCase) viewer_->setCurrentSearchResultIndex(row);
    viewer_->pageNavigator()->jump(model->resultAtIndex(row));
    updateSearch();
}

void MainWindow::printDocument()
{
    if (!document_ || document_->pageCount() == 0) return;

    QPointer<QPdfDocument> document = document_;
    const int angle = static_cast<DocumentTab *>(documentTabs_->currentWidget())->angle;
    const int currentPage = viewer_->pageNavigator()->currentPage() + 1;
    QPrinter printer(QPrinter::HighResolution);
    printer.setDocName(QFileInfo(currentFilePath_).fileName());
    QPrintDialog dialog(&printer, this);
    dialog.setMinMax(1, document->pageCount());
    dialog.setFromTo(1, document->pageCount());
    dialog.setOption(QAbstractPrintDialog::PrintPageRange, true);
    dialog.setOption(QAbstractPrintDialog::PrintCurrentPage, true);
    if (dialog.exec() != QDialog::Accepted || !document) return;

    QList<int> pages;
    const QPageRanges ranges = printer.pageRanges();
    for (int page = 1; page <= document->pageCount(); ++page) {
        bool selected = true;
        if (printer.printRange() == QPrinter::CurrentPage)
            selected = page == currentPage;
        else if (printer.printRange() == QPrinter::PageRange)
            selected = ranges.isEmpty() ? page >= printer.fromPage() && page <= printer.toPage()
                                        : ranges.contains(page);
        if (selected) pages.append(page - 1);
    }
    if (pages.isEmpty()) {
        QMessageBox::warning(this, tr("Print"), tr("No pages were selected for printing."));
        return;
    }
    if (printer.pageOrder() == QPrinter::LastPageFirst)
        std::reverse(pages.begin(), pages.end());

    QProgressDialog progress(tr("Preparing pages for printing…"), tr("Cancel"), 0, pages.size(), this);
    progress.setWindowModality(Qt::WindowModal);
    progress.setMinimumDuration(0);
    progress.setAutoClose(false);
    progress.show();
    QPainter painter;
    if (!painter.begin(&printer)) {
        QMessageBox::critical(this, tr("Print failed"), tr("Could not start the print job. Check the selected printer."));
        return;
    }
    bool failed = false;
    bool cancelled = false;
    for (int i = 0; i < pages.size(); ++i) {
        progress.setValue(i);
        QCoreApplication::processEvents();
        if (progress.wasCanceled() || !document) { cancelled = true; break; }
        if (i > 0 && !printer.newPage()) { failed = true; break; }
        QSizeF pageSize = document->pagePointSize(pages.at(i));
        if (angle % 180) pageSize.transpose();
        const QRectF printable = printer.pageLayout().paintRectPixels(printer.resolution());
        if (pageSize.isEmpty() || printable.isEmpty()) { failed = true; break; }
        QSizeF target = pageSize.scaled(printable.size(), Qt::KeepAspectRatio);
        // Bound the raster to roughly 200 DPI and 16 million pixels per page.
        const qreal dpiScale = qMin<qreal>(1.0, 200.0 / qMax(1, printer.resolution()));
        QSizeF raster = target * dpiScale;
        const qreal pixels = raster.width() * raster.height();
        if (pixels > 16000000.0) raster *= qSqrt(16000000.0 / pixels);
        const QSize imageSize(qMax(1, qRound(raster.width())), qMax(1, qRound(raster.height())));
        QImage image = document->render(pages.at(i), angle % 180 ? imageSize.transposed() : imageSize);
        if (angle) image = image.transformed(QTransform().rotate(angle));
        if (image.isNull()) { failed = true; break; }
        const QRectF targetRect(QPointF((printable.width() - target.width()) / 2,
                                        (printable.height() - target.height()) / 2), target);
        painter.fillRect(targetRect, Qt::white);
        painter.drawImage(targetRect, image);
    }
    if (cancelled || failed) printer.abort();
    const bool ended = painter.end();
    progress.close();
    if (failed || (!cancelled && !ended))
        QMessageBox::critical(this, tr("Print failed"), tr("The print job could not be completed. Some pages may have already been sent to the printer."));
}

void MainWindow::loadBookmarks()
{
    bookmarks_->clear();
    QSettings settings;
    const QString key = QString::fromLatin1(currentFilePath_.toUtf8().toHex());
    const QVariantList pages = settings.value(QStringLiteral("bookmarks/") + key).toList();
    for (const QVariant &value : pages) {
        const int page = value.toInt();
        if (page >= 0 && page < document_->pageCount()) {
            auto *item = new QListWidgetItem(tr("Page %1").arg(document_->pageLabel(page)), bookmarks_);
            item->setData(Qt::UserRole, page);
        }
    }
}

void MainWindow::saveBookmarks()
{
    QVariantList pages;
    for (int i = 0; i < bookmarks_->count(); ++i)
        pages.append(bookmarks_->item(i)->data(Qt::UserRole));
    QSettings settings;
    const QString key = QString::fromLatin1(currentFilePath_.toUtf8().toHex());
    settings.setValue(QStringLiteral("bookmarks/") + key, pages);
}

void MainWindow::updateWindowTitle()
{
    const QString name = currentFilePath_.isEmpty()
        ? tr("Paperpicked PDF")
        : tr("%1 — Paperpicked PDF").arg(QFileInfo(currentFilePath_).fileName());
    setWindowTitle(name);
}

void MainWindow::updatePageStatus(int pageIndex)
{
    if (!document_ || document_->pageCount() <= 0)
        return;

    const QSignalBlocker blocker(pageInput_);
    pageInput_->setValue(qBound(1, pageIndex + 1, document_->pageCount()));
    previousPageAction_->setEnabled(pageIndex > 0);
    nextPageAction_->setEnabled(pageIndex + 1 < document_->pageCount());
}

void MainWindow::changeZoom(qreal factor)
{
    if (!document_)
        return;

    viewer_->setZoomMode(QPdfView::ZoomMode::Custom);
    viewer_->setZoomFactor(qBound<qreal>(0.1, viewer_->zoomFactor() * factor, 5.0));
}

void MainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls() && !event->mimeData()->urls().isEmpty()
        && event->mimeData()->urls().first().isLocalFile()) {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void MainWindow::dropEvent(QDropEvent *event)
{
    const QList<QUrl> urls = event->mimeData()->urls();
    if (!urls.isEmpty() && urls.first().isLocalFile()) {
        for (const QUrl &url : urls)
            if (url.isLocalFile()) openDocument(url.toLocalFile());
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}
