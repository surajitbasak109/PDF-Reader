#include "main_window.h"

#include <QAction>
#include <QDockWidget>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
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
#include <QPdfView>
#include <QSignalBlocker>
#include <QSettings>
#include <QPushButton>
#include <QStatusBar>
#include <QStackedWidget>
#include <QSpinBox>
#include <QStyle>
#include <QToolBar>
#include <QTabWidget>
#include <QTreeView>
#include <QUrl>
#include <QVBoxLayout>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle(tr("PDF Reader"));
    resize(1000, 700);

    centralStack_ = new QStackedWidget(this);
    viewer_ = new QPdfView(centralStack_);
    viewer_->setPageMode(QPdfView::PageMode::MultiPage);
    auto *placeholder = new QLabel(tr("Open a PDF to start reading."), centralStack_);
    placeholder->setAlignment(Qt::AlignCenter);
    centralStack_->addWidget(placeholder);
    centralStack_->addWidget(viewer_);
    setCentralWidget(centralStack_);

    auto *sidebar = new QDockWidget(tr("Navigation"), this);
    sidebar->setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
    auto *tabs = new QTabWidget(sidebar);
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
    resizeDocks({sidebar}, {240}, Qt::Horizontal);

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
        const QString filePath = QFileDialog::getOpenFileName(
            this, tr("Open PDF"), QString(), tr("PDF documents (*.pdf);;All files (*)"));
        if (!filePath.isEmpty())
            openDocument(filePath);
    });
    fileMenu->addSeparator();
    QAction *exitAction = fileMenu->addAction(tr("E&xit"));
    exitAction->setShortcut(QKeySequence::Quit);
    connect(exitAction, &QAction::triggered, this, &QWidget::close);

    QToolBar *navigationBar = addToolBar(tr("Reading"));
    navigationBar->setMovable(false);
    openAction->setIcon(style()->standardIcon(QStyle::SP_DialogOpenButton));
    openAction->setToolTip(tr("Open PDF"));
    navigationBar->addAction(openAction);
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
    pageTotalLabel_ = new QLabel(tr("of 0"), navigationBar);
    navigationBar->addWidget(pageTotalLabel_);
    zoomLabel_ = new QLabel(tr("—"), navigationBar);
    zoomLabel_->setToolTip(tr("Zoom percentage"));
    navigationBar->addWidget(zoomLabel_);
    connect(viewer_, &QPdfView::zoomFactorChanged, this, [this](qreal factor) {
        zoomLabel_->setText(tr("%1%").arg(qRound(factor * 100)));
    });

    navigationBar->addSeparator();
    QAction *zoomOutAction = navigationBar->addAction(tr("Zoom out"));
    zoomOutAction->setShortcut(QKeySequence::ZoomOut);
    zoomOutAction->setToolTip(tr("Zoom out"));
    QAction *zoomInAction = navigationBar->addAction(tr("Zoom in"));
    zoomInAction->setShortcut(QKeySequence::ZoomIn);
    zoomInAction->setToolTip(tr("Zoom in"));
    QAction *fitWidthAction = navigationBar->addAction(tr("Fit width"));
    fitWidthAction->setToolTip(tr("Fit page width to the window"));
    QAction *fitPageAction = navigationBar->addAction(tr("Fit page"));
    fitPageAction->setToolTip(tr("Fit the whole page in the window"));
    QAction *continuousAction = navigationBar->addAction(tr("Fit width and continuous"));
    continuousAction->setToolTip(tr("Fit width and scroll continuously"));
    zoomActions_ = {zoomOutAction, zoomInAction, fitWidthAction, fitPageAction, continuousAction};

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
    connect(viewer_->pageNavigator(), &QPdfPageNavigator::currentPageChanged,
            this, &MainWindow::updatePageStatus);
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
    previousPageAction_->setEnabled(false);
    nextPageAction_->setEnabled(false);
    for (QAction *action : zoomActions_)
        action->setEnabled(false);

    statusBar()->showMessage(tr("Ready"));
    setAcceptDrops(true);
}

void MainWindow::openDocument(const QString &filePath)
{
    auto *candidate = new QPdfDocument(this);
    QPdfDocument::Error error = candidate->load(filePath);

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

    QPdfDocument *oldDocument = document_;
    document_ = candidate;
    currentFilePath_ = QFileInfo(filePath).absoluteFilePath();
    viewer_->setDocument(document_);
    viewer_->pageNavigator()->clear();
    outlineModel_->setDocument(document_);
    outlineMessage_->setText(outlineModel_->rowCount() == 0 ? tr("This PDF has no outline.") : QString());
    outlineMessage_->setVisible(outlineModel_->rowCount() == 0);
    addBookmark_->setEnabled(document_->pageCount() > 0);
    loadBookmarks();
    centralStack_->setCurrentWidget(viewer_);
    if (oldDocument)
        oldDocument->deleteLater();

    updateWindowTitle();
    pageInput_->setEnabled(document_->pageCount() > 0);
    pageInput_->setRange(1, qMax(1, document_->pageCount()));
    pageTotalLabel_->setText(tr("of %1").arg(document_->pageCount()));
    previousPageAction_->setEnabled(document_->pageCount() > 1);
    nextPageAction_->setEnabled(document_->pageCount() > 1);
    for (QAction *action : zoomActions_)
        action->setEnabled(document_->pageCount() > 0);
    viewer_->setZoomMode(QPdfView::ZoomMode::FitInView);
    zoomLabel_->setText(tr("%1%").arg(qRound(viewer_->zoomFactor() * 100)));
    updatePageStatus(viewer_->pageNavigator()->currentPage());
    statusBar()->showMessage(tr("%1 pages").arg(document_->pageCount()));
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
        ? tr("PDF Reader")
        : tr("%1 — PDF Reader").arg(QFileInfo(currentFilePath_).fileName());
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
        openDocument(urls.first().toLocalFile());
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}
