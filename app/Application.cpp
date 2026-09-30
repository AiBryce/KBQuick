#include "Application.h"        // for AppCore
#include "TrayManager.h"        // system tray manager
#include "HotkeyManager.h"      // hotkey manager
#include "ConfigManager.h"
#include "preview/PreviewManager.h"         // markdown -> html preview
#include "ui/MainWindow.h"
#include "ui/EditorView.h"
#include "ui/FileManagementView.h"
#include "ui/ClipboardPanel.h"
#include "clipboard/ClipboardMonitor.h"
#include "clipboard/ClipboardStore.h"
#include "core/Document.h"
#include "editor/SourceEditor.h"
#include "Qsci/qsciscintilla.h"
#include "Qsci/qsciscintillabase.h"
#include "storage/DocumentLoader.h"
#include "storage/DocumentSaver.h"
#include "storage/DocumentInitializer.h"
#include "storage/MetaJson.h"
#include "storage/AssetImporter.h"
#include "app/Logger.h"
#include "platform/AppPermission.h"
#include <QApplication>
#include <QGuiApplication>
#include <QScreen>
#include <QFileDialog>
#include <QMessageBox>
#include <QDebug>
#include <QDir>
#include <ctime>
#include <QDateTime>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QInputDialog>
#include <QFileInfo>
#include <QPushButton>
#include <QLocale>
#include <system_error>

AppCore::AppCore()
    : main_window_(nullptr), editor_view_(nullptr), current_doc_(nullptr), tray_manager_(nullptr), hotkey_manager_(nullptr), config_manager_(nullptr), preview_manager_(nullptr), single_lock_(nullptr), is_running_(false)
{
}

AppCore::~AppCore()
{
    Shutdown();
}

void AppCore::Start()
{
    is_running_ = true;

    KB_LOG_INFO("AppCore::Start: begin");

    QString lockPath = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    single_lock_ = new QLockFile(lockPath + QLatin1String("/KBQuick.lock"));
    single_lock_->setStaleLockTime(0);

    if (!single_lock_->tryLock())
    {
        KB_LOG_WARN("AppCore::Start: another instance is running, lockPath={}", lockPath.toStdString());
        QMessageBox::warning(nullptr, "KBQuick", QString::fromUtf8("程序已在运行中"));
        QApplication::quit();
        return;
    }
    KB_LOG_DEBUG("AppCore::Start: single instance lock acquired");

    if (!AppPermission::CanWriteToAppDir())
    {
        KB_LOG_WARN("AppCore::Start: no write permission to app directory");

        if (!AppPermission::IsRunningAsAdmin())
        {
            KB_LOG_INFO("AppCore::Start: not running as admin, prompting user...");

            QMessageBox msgBox;
            msgBox.setWindowTitle("KBQuick");
            msgBox.setIcon(QMessageBox::Warning);
            msgBox.setText(QString::fromUtf8("KBQuick 需要写入权限才能正常工作"));
            msgBox.setInformativeText(QString::fromUtf8(
                "当前程序目录没有写入权限（可能位于 Program Files 等受保护目录），\n"
                "导致浏览器预览、日志记录等功能无法使用。\n\n"
                "建议以管理员身份重新运行程序。\n"
                "注意：不建议安装到受保护目录，因为这会破坏开机自启时的静默启动（也即开机会有提示框）。"));
            QPushButton *btnElevate = msgBox.addButton(
                QString::fromUtf8("以管理员身份重新运行"), QMessageBox::AcceptRole);
            QPushButton *btnContinue = msgBox.addButton(
                QString::fromUtf8("继续运行（部分功能不可用）"), QMessageBox::RejectRole);
            msgBox.setDefaultButton(btnElevate);
            msgBox.exec();

            if (msgBox.clickedButton() == btnElevate)
            {
                KB_LOG_INFO("AppCore::Start: user chose to elevate");
                if (AppPermission::RestartAsAdmin())
                {

                    KB_LOG_INFO("AppCore::Start: releasing single instance lock before exit");
                    single_lock_->unlock();
                    delete single_lock_;
                    single_lock_ = nullptr;
                    KB_LOG_INFO("AppCore::Start: exiting current process for elevation");
                    QApplication::quit();
                    return;
                }
                else
                {
                    KB_LOG_ERROR("AppCore::Start: elevation request failed, continuing without admin");
                }
            }
            else
            {
                KB_LOG_WARN("AppCore::Start: user chose to continue without admin");
            }
        }
        else
        {
            KB_LOG_WARN("AppCore::Start: already admin but still cannot write, continuing anyway");
        }
    }
    else
    {
        KB_LOG_DEBUG("AppCore::Start: write permission OK");
    }

    KB_LOG_INFO("AppCore::Start: calling InitConfig()...");
    InitConfig();
    KB_LOG_INFO("AppCore::Start: InitConfig() done");

    try
    {
        KB_LOG_INFO("AppCore::Start: calling CreateMainWindow()...");
        CreateMainWindow();
        KB_LOG_INFO("AppCore::Start: CreateMainWindow() done");
    }
    catch (const std::exception &e)
    {
        KB_LOG_ERROR("AppCore::Start: CreateMainWindow() failed: {}", e.what());
        QMessageBox::critical(nullptr, "KBQuick", QString("创建窗口失败:\n%1").arg(e.what()));
        QApplication::quit();
        return;
    }

    try
    {
        KB_LOG_INFO("AppCore::Start: calling InitTray()...");
        InitTray();
        KB_LOG_INFO("AppCore::Start: InitTray() done");
    }
    catch (const std::exception &e)
    {
        KB_LOG_WARN("AppCore::Start: InitTray() failed: {}", e.what());
    }
    catch (...)
    {
        KB_LOG_WARN("AppCore::Start: InitTray() failed with unknown exception");
    }

    try
    {
        KB_LOG_INFO("AppCore::Start: calling InitHotkeys()...");
        InitHotkeys();
        KB_LOG_INFO("AppCore::Start: InitHotkeys() done");
    }
    catch (const std::exception &e)
    {
        KB_LOG_WARN("AppCore::Start: InitHotkeys() failed: {}", e.what());
    }
    catch (...)
    {
        KB_LOG_WARN("AppCore::Start: InitHotkeys() failed with unknown exception");
    }

    KB_LOG_INFO("AppCore::Start: calling InitPreview()...");
    InitPreview();
    KB_LOG_INFO("AppCore::Start: InitPreview() done");

    KB_LOG_INFO("AppCore::Start: calling InitClipboard()...");
    InitClipboard();
    KB_LOG_INFO("AppCore::Start: InitClipboard() done");

    main_window_->SetAlwaysOnTop(config_manager_->IsAlwaysOnTop());

    bool autoStart = QApplication::arguments().contains("--autostart");
    if (autoStart)
    {
        KB_LOG_INFO("AppCore::Start: autostart mode");
        main_window_->hide();
        if (config_manager_->HasWorkDocument())
        {
            OpenDocument(std::filesystem::path(config_manager_->GetWorkDocument().toStdWString()));
            work_dir_initialized_ = true;
        }
    }
    else
    {
        KB_LOG_INFO("AppCore::Start: normal mode, showing main window");
        main_window_->show();
        main_window_->raise();
        main_window_->activateWindow();
        editor_view_->ShowHome();
    }

    KB_LOG_INFO("AppCore::Start: completed successfully");
}

void AppCore::Shutdown()
{
    if (!is_running_)
        return;
    is_running_ = false;

    try
    {
        SaveCurrentDocument();
    }
    catch (...)
    {
    }

    if (config_manager_)
    {
        if (main_window_ && main_window_->isVisible())
        {
            config_manager_->SetWindowPosition(main_window_->pos());
            config_manager_->SetWindowSize(main_window_->size());
        }
        config_manager_->SaveNow();
    }

    if (preview_manager_)
    {
        preview_manager_->stopPreview();
    }

    if (clipboard_monitor_)
    {
        clipboard_monitor_->Stop();
    }
    if (clipboard_panel_)
    {
        delete clipboard_panel_;
        clipboard_panel_ = nullptr;
    }
    if (clipboard_store_)
    {
        clipboard_store_->Flush();
        delete clipboard_store_;
        clipboard_store_ = nullptr;
    }

    if (single_lock_)
    {
        if (single_lock_->isLocked())
        {
            single_lock_->unlock();
        }
        delete single_lock_;
        single_lock_ = nullptr;
    }
}

MainWindow *AppCore::GetMainWindow() const
{
    return main_window_;
}

ConfigManager *AppCore::GetConfigManager() const
{
    return config_manager_;
}

QString AppCore::GetCurrentDocumentPath() const
{
    Document *doc = current_doc_;
    if (!doc && editor_view_)
    {
        doc = editor_view_->GetDocument();
    }
    if (!doc)
        return {};

    auto path = doc->GetPath();
    if (path.empty())
        return {};

    return QString::fromStdWString(path.wstring());
}

void AppCore::OnMediaFilesDropped(const QStringList &localFiles)
{
    // 早退保护：无文件、无编辑器、无 bundle 目录时直接返回
    if (localFiles.isEmpty() || !editor_view_)
        return;

    const QString bundleDir = GetCurrentDocumentPath();
    if (bundleDir.isEmpty())
        return;

    // 读取阈值并换算为字节：limitMb <= 0 视为不限制
    const int limitMb = config_manager_ ? config_manager_->GetMediaSizeLimitMb() : 10;
    const qint64 limitBytes = (limitMb <= 0)
                                  ? -1 // -1 = 不限制
                                  : static_cast<qint64>(limitMb) * 1024 * 1024;

    // ① 筛选「需要复制 且 超过阈值」的文件（bundle 内文件本就不复制，跳过检查）
    QStringList oversized;
    if (limitBytes > 0)
    {
        for (const QString &file : localFiles)
        {
            const QFileInfo fi(file);
            if (!fi.exists() || fi.isDir())
                continue;
            if (AssetImporter::isInsideBundle(file, bundleDir))
                continue;
            if (fi.size() > limitBytes)
                oversized << file;
        }
    }

    // ② 有超限文件则只弹一次窗，本批统一决策
    enum class Policy
    {
        Copy,
        Absolute,
        Skip
    };
    Policy policy = Policy::Copy;

    if (!oversized.isEmpty())
    {
        QStringList listed;
        for (const QString &file : oversized)
        {
            const QFileInfo fi(file);
            listed << QStringLiteral("  • %1（%2）")
                          .arg(fi.fileName())
                          .arg(QLocale().formattedDataSize(fi.size()));
        }

        QMessageBox box(main_window_);
        box.setIcon(QMessageBox::Warning);
        box.setWindowTitle(QStringLiteral("文件超过大小限制"));
        box.setText(QStringLiteral("以下文件超过 %1 MB 的大小限制：\n\n%2")
                        .arg(limitMb)
                        .arg(listed.join(QLatin1Char('\n'))));
        box.setInformativeText(QStringLiteral(
            "请选择处理方式：\n\n"
            "• 复制到文档：把文件复制到 assets/ 目录，文档可独立分发与转移。\n"
            "• 引用绝对地址：不复制文件，仅在文档中写入本地绝对路径（file:///…）。\n"
            "    注意：源文件被移动、重命名或删除后，将无法再链接到该文件。"));
        QAbstractButton *copyBtn =
            box.addButton(QStringLiteral("复制到文档"), QMessageBox::AcceptRole);
        QAbstractButton *absBtn =
            box.addButton(QStringLiteral("引用绝对地址"), QMessageBox::ActionRole);
        box.addButton(QStringLiteral("取消"), QMessageBox::RejectRole);
        box.setDefaultButton(qobject_cast<QPushButton *>(copyBtn));
        box.exec();

        const QAbstractButton *clicked = box.clickedButton();
        if (clicked == copyBtn)
            policy = Policy::Copy;
        else if (clicked == absBtn)
            policy = Policy::Absolute;
        else
            policy = Policy::Skip;
    }

    // ③ 逐文件生成引用，最后一次性插入（保持单一 undo）
    QStringList lines;
    for (const QString &file : localFiles)
    {
        const bool isOversized = oversized.contains(file);
        if (isOversized && policy == Policy::Skip)
            continue; // 用户放弃该文件：不复制、不插入

        QString ref;
        if (isOversized && policy == Policy::Absolute)
            ref = AssetImporter::buildAbsoluteReference(file); // 不复制，仅写 file:///…
        else
            ref = AssetImporter::importToBundle(file, bundleDir); // 复制 + 相对路径
        if (ref.isEmpty())
            continue;

        const QString title = QFileInfo(file).completeBaseName();
        // 图片与视频写法完全一致：![标题](引用)
        // 视频与否由渲染阶段按 src 扩展名推断，此处无需区分
        lines << QStringLiteral("![%1](%2)").arg(title, ref);
    }

    if (lines.isEmpty())
        return;
    editor_view_->GetSourceEditor()->insertMarkdown(lines.join(QLatin1Char('\n')));
}

void AppCore::OnEnterEditor()
{
    if (work_dir_initialized_)
    {
        editor_view_->ShowEditor();
        return;
    }

    InitWorkDirectory();
    work_dir_initialized_ = true;
    editor_view_->ShowEditor();
}

void AppCore::InitWorkDirectory()
{

    if (config_manager_->HasWorkDocument())
    {
        auto path = std::filesystem::path(config_manager_->GetWorkDocument().toStdWString());
        if (DocumentInitializer::IsValidNoteBundle(path))
        {
            OpenDocument(path);
            return;
        }
    }

    QString dir = QFileDialog::getExistingDirectory(main_window_, "选择工作目录");
    if (dir.isEmpty())
    {
        QApplication::quit();
        return;
    }

    auto workDir = std::filesystem::path(dir.toStdWString());
    CreateNewNoteInDirectory(workDir);
}

void AppCore::CreateNewNoteInDirectory(const std::filesystem::path &dir)
{
    QSet<QString> existingNames;
    QString qDir = QString::fromStdWString(dir.wstring());
    QDir directory(qDir);
    const auto entries = directory.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto &entry : entries)
    {
        existingNames.insert(entry.toLower());
    }

    QString title = "未命名文档";
    int counter = 1;
    while (existingNames.contains((title + DocumentInitializer::kBundleExtension).toLower()))
    {
        title = QString("未命名文档%1").arg(counter++);
        if (counter >= 1000)
            break;
    }

    try
    {
        auto path = DocumentInitializer::CreateNoteBundle(dir, title.toStdWString());
        config_manager_->SetWorkDocument(
            QString::fromStdWString(path.wstring()));
        config_manager_->MarkDirty();
        OpenDocument(path);
    }
    catch (const std::exception &e)
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString("创建文档失败:\n%1").arg(e.what()));
    }
}

void AppCore::OpenDocument(const std::filesystem::path &note_path)
{

    if (!DocumentInitializer::IsValidNoteBundle(note_path))
        return;

    auto *doc = new Document();
    doc->SetPath(note_path);

    std::filesystem::path content_path = note_path / "content.md";
    std::string content = DocumentLoader::Load(content_path);
    doc->LoadContent(content);

    if (current_doc_)
    {
        delete current_doc_;
    }
    current_doc_ = doc;

    if (editor_view_)
    {
        editor_view_->SetDocument(doc);
    }

    if (main_window_)
    {
        QString name = QString::fromStdWString(note_path.filename().wstring());
        main_window_->UpdateStatusInfo(name, 0, 0);
        main_window_->SetIndicatorColor(QColor("#4caf50"));
    }

    if (preview_manager_)
    {
        preview_manager_->setDocumentPath(GetCurrentDocumentPath());
    }

    QString docPath = QString::fromStdWString(note_path.wstring());
    config_manager_->AddRecentFile(docPath);
    config_manager_->MarkDirty();
}

void AppCore::SaveCurrentDocument()
{
    Document *doc = current_doc_;
    if (!doc && editor_view_)
    {
        doc = editor_view_->GetDocument();
    }
    if (!doc)
        return;

    if (!doc->IsDirty())
        return;

    auto path = doc->GetPath();
    if (path.empty())
        return;

    std::string output_text;
    if (editor_view_)
    {
        auto *sci = editor_view_->GetSourceEditor()->scintilla();
        int len = sci->SendScintilla(QsciScintillaBase::SCI_GETLENGTH);
        QByteArray utf8(len + 1, Qt::Uninitialized);
        sci->SendScintilla(QsciScintillaBase::SCI_GETTEXT, len + 1, utf8.data());
        utf8.resize(len);
        output_text = std::string(utf8.constData(), utf8.size());
    }
    else
    {
        output_text = doc->Text();
    }

    std::filesystem::path content_path = path / "content.md";
    DocumentSaver saver;
    saver.Save(content_path, output_text);

    try
    {
        DocumentMeta meta = MetaJson::Load(path / "meta.json");
        meta.updated_at = std::time(nullptr);
        MetaJson::Save(path / "meta.json", meta);
    }
    catch (...)
    {
    }

    if (main_window_)
    {
        QString name = QString::fromStdWString(path.filename().wstring());
        main_window_->UpdateStatusInfo(name, 0, 0);
    }

    doc->MarkClean();

    if (main_window_)
    {
        main_window_->SetIndicatorColor(QColor("#4caf50"));
    }
}

void AppCore::CreateNewDocumentInWorkDir()
{
    SaveCurrentDocument();

    auto workDir = config_manager_->GetWorkDirectory();
    if (workDir.empty())
    {
        QMessageBox::warning(main_window_, "KBQuick", "请先设置工作目录");
        return;
    }

    CreateNewNoteInDirectory(workDir);
}

void AppCore::OpenDocumentDialog()
{
    SaveCurrentDocument();

    QString dir = QFileDialog::getExistingDirectory(
        main_window_, "打开文档",
        QString(),
        QFileDialog::ShowDirsOnly);

    if (dir.isEmpty())
        return;
    auto docPath = std::filesystem::path(dir.toStdWString());

    if (!DocumentInitializer::IsValidNoteBundle(docPath))
    {
        QMessageBox::warning(main_window_, "KBQuick", "所选文件夹不是有效的文档");
        return;
    }

    auto workDir = docPath.parent_path();
    config_manager_->SetWorkDocument(dir);
    config_manager_->MarkDirty();
    OpenDocument(docPath);
}

void AppCore::SetNewWorkDirectory()
{
    SaveCurrentDocument();

    QString dir = QFileDialog::getExistingDirectory(main_window_, "选择新的工作目录");
    if (dir.isEmpty())
        return;

    auto workDir = std::filesystem::path(dir.toStdWString());
    CreateNewNoteInDirectory(workDir);
}

void AppCore::RenameCurrentDocument(const QString &filePath, const QString &newName)
{
    auto oldPath = std::filesystem::path(filePath.toStdWString());
    if (!std::filesystem::exists(oldPath))
        return;

    QString baseName = newName;
    if (!baseName.endsWith(QLatin1String(".kbqnote")) &&
        !baseName.endsWith(QLatin1String(".note")))
        baseName += QLatin1String(DocumentInitializer::kBundleExtension);

    auto parent = oldPath.parent_path();
    auto newPath = parent / baseName.toStdWString();

    if (std::filesystem::exists(newPath) && newPath != oldPath)
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("文档 \"%1\" 已存在").arg(newName));
        return;
    }

    if (newPath == oldPath)
        return;

    std::error_code ec;
    std::filesystem::rename(oldPath, newPath, ec);
    if (ec)
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("重命名失败:\n%1").arg(QString::fromStdString(ec.message())));
        return;
    }

    config_manager_->RemoveRecentFile(filePath);
    config_manager_->AddRecentFile(QString::fromStdWString(newPath.wstring()));
    config_manager_->MarkDirty();

    if (current_doc_ && current_doc_->GetPath() == oldPath)
    {
        current_doc_->SetPath(newPath);
        config_manager_->SetWorkDocument(
            QString::fromStdWString(newPath.wstring()));
        config_manager_->MarkDirty();
    }

    if (main_window_)
    {
        QString name = QString::fromStdWString(newPath.filename().wstring());
        main_window_->UpdateStatusInfo(name, 0, 0);
    }

    main_window_->UpdateFileManagementLists(
        GetWorkDirectoryFiles(),
        config_manager_->GetRecentFiles(),
        QString::fromStdWString(newPath.wstring()));
    main_window_->SetFileManagementSelection(
        QString::fromStdWString(newPath.wstring()));
}

void AppCore::OnContentChangedForAutoSave()
{
    if (auto_save_timer_)
    {
        auto_save_timer_->start(500);
    }

    if (main_window_)
    {
        main_window_->SetIndicatorColor(QColor("#f44336"));
    }
}

void AppCore::OnAutoSaveTimeout()
{
    Document *doc = current_doc_;
    if (!doc && editor_view_)
    {
        doc = editor_view_->GetDocument();
    }
    if (!doc || !doc->IsDirty())
        return;

    SaveCurrentDocument();
}

void AppCore::ToggleWindowVisibility()
{
    if (!main_window_)
        return;

    if (main_window_->isVisible())
    {
        main_window_->hide();
    }
    else
    {
        main_window_->show();
        main_window_->raise();
        main_window_->activateWindow();
    }
}

void AppCore::EnableAutoStart()
{
    QString appPath = QDir::toNativeSeparators(QApplication::applicationFilePath());
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                  QSettings::NativeFormat);
    reg.setValue("KBQuick", "\"" + appPath + "\" --autostart");
    reg.sync();
}

void AppCore::DisableAutoStart()
{
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                  QSettings::NativeFormat);
    reg.remove("KBQuick");
    reg.sync();
}

bool AppCore::IsAutoStartEnabled() const
{
    QSettings reg("HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run",
                  QSettings::NativeFormat);
    return reg.contains("KBQuick");
}

void AppCore::ToggleAutoStart()
{
    if (IsAutoStartEnabled())
    {
        DisableAutoStart();
    }
    else
    {
        EnableAutoStart();
    }
}

void AppCore::TogglePreview()
{
    KB_LOG_INFO("TogglePreview: called, preview_manager_={}, editor_view_={}",
                (void *)preview_manager_, (void *)editor_view_);

    if (!preview_manager_ || !editor_view_)
    {
        KB_LOG_ERROR("TogglePreview: null pointer! preview_manager_={}, editor_view_={}",
                     (void *)preview_manager_, (void *)editor_view_);
        return;
    }

    QString docPath = GetCurrentDocumentPath();
    KB_LOG_INFO("TogglePreview: docPath={}", docPath.toStdString());
    preview_manager_->togglePreview(docPath);
}

QStringList AppCore::GetWorkDirectoryFiles() const
{
    QStringList result;
    auto workDir = config_manager_->GetWorkDirectory();
    if (workDir.empty())
        return result;

    QDir dir(QString::fromStdWString(workDir.wstring()));
    auto entries = dir.entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
    for (const auto &entry : entries)
    {
        QString fullPath = dir.absoluteFilePath(entry);
        auto path = std::filesystem::path(fullPath.toStdWString());
        if (DocumentInitializer::IsValidNoteBundle(path))
        {
            result.append(fullPath);
        }
    }
    return result;
}

void AppCore::InitConfig()
{
    config_manager_ = new ConfigManager();
    config_manager_->Load();
}

void AppCore::CreateMainWindow()
{
    KB_LOG_INFO("CreateMainWindow: begin");

    main_window_ = new MainWindow();
    main_window_->SetAppCore(this);
    KB_LOG_INFO("CreateMainWindow: MainWindow created");

    QPoint pos = config_manager_->GetWindowPosition();
    QSize size = config_manager_->GetWindowSize();

    if (size.width() < 400 || size.height() < 300)
    {
        size = QSize(800, 600);
    }

    bool pos_valid = false;
    QScreen *primary = QGuiApplication::primaryScreen();
    if (primary)
    {
        QRect screen_rect = primary->availableGeometry();
        QRect win_rect(pos, size);
        QRect intersection = screen_rect.intersected(win_rect);

        if (intersection.width() >= 100 && intersection.height() >= 50)
        {
            pos_valid = true;
        }
    }

    main_window_->resize(size);
    if (pos_valid)
    {
        main_window_->move(pos);
    }

    editor_view_ = main_window_->GetEditor();
    KB_LOG_INFO("CreateMainWindow: editor_view_={}", (void *)editor_view_);

    // 媒体文件拖拽/粘贴：EditorView 仅转发，编排逻辑在 AppCore
    QObject::connect(editor_view_, &EditorView::mediaFilesDropped,
                     this, &AppCore::OnMediaFilesDropped);

    QObject::connect(editor_view_, &EditorView::EnterEditorRequested,
                     this, &AppCore::OnEnterEditor);
    QObject::connect(editor_view_, &EditorView::SaveRequested,
                     this, &AppCore::SaveCurrentDocument);
    QObject::connect(editor_view_, &EditorView::OpenRequested,
                     this, &AppCore::OpenDocumentDialog);
    QObject::connect(editor_view_, &EditorView::NewFileRequested,
                     this, &AppCore::CreateNewDocumentInWorkDir);
    QObject::connect(editor_view_, &EditorView::SetDefaultDirRequested,
                     this, &AppCore::SetNewWorkDirectory);
    QObject::connect(main_window_, &MainWindow::RenameRequested,
                     this, &AppCore::RenameCurrentDocument);

    QObject::connect(editor_view_, &EditorView::RenameCurrentFileRequested,
                     this, [this]()
                     {
        QString docPath = GetCurrentDocumentPath();
        if (docPath.isEmpty()) return;
        SaveCurrentDocument();
        bool ok = false;
        QFileInfo fi(docPath);
        QString oldName = fi.completeBaseName();
        QString newName = QInputDialog::getText(
            main_window_, QString::fromUtf8("重命名文件"),
            QString::fromUtf8("新文件名:"),
            QLineEdit::Normal, oldName, &ok);
        if (ok && !newName.trimmed().isEmpty()) {
            RenameCurrentDocument(docPath, newName.trimmed());
        } });

    QObject::connect(main_window_, &MainWindow::SearchRequested,
                     this, [this](const QString &pattern, bool cs, bool ww, bool re)
                     { editor_view_->Search(pattern, cs, ww, re); });
    QObject::connect(main_window_, &MainWindow::SearchNextRequested,
                     editor_view_, &EditorView::SearchNext);
    QObject::connect(main_window_, &MainWindow::SearchPrevRequested,
                     editor_view_, &EditorView::SearchPrev);
    QObject::connect(main_window_, &MainWindow::SearchClosed,
                     editor_view_, &EditorView::ClearSearchHighlights);
    QObject::connect(editor_view_, &EditorView::SearchMatchCountChanged,
                     main_window_, &MainWindow::UpdateSearchMatchCount);

    QObject::connect(main_window_, &MainWindow::StatusBarLeftDoubleClicked,
                     this, [this]()
                     { main_window_->EnterFileManagement(
                           GetWorkDirectoryFiles(),
                           config_manager_->GetRecentFiles(),
                           GetCurrentDocumentPath()); });

    QObject::connect(main_window_, &MainWindow::FileOpenRequested,
                     this, [this](const QString &filePath)
                     {
        auto path = std::filesystem::path(filePath.toStdWString());
        if (DocumentInitializer::IsValidNoteBundle(path)) {
            SaveCurrentDocument();
            OpenDocument(path);
            main_window_->ExitFileManagement();
        } });

    QObject::connect(main_window_, &MainWindow::FileManagementClosed,
                     main_window_, &MainWindow::ExitFileManagement);

    QObject::connect(main_window_, &MainWindow::StatusIndicatorDoubleClicked,
                     this, [this]()
                     {
        Document* doc = current_doc_;
        if (!doc && editor_view_) {
            doc = editor_view_->GetDocument();
        }
        bool saved = doc ? !doc->IsDirty() : true;
        QString saveTime;
        QString docPath = GetCurrentDocumentPath();
         
        if (doc) {
            auto path = doc->GetPath();
            if (!path.empty()) {
                try {
                    DocumentMeta meta = MetaJson::Load(path / "meta.json");
                    auto* tm = std::localtime(&meta.updated_at);
                    char buf[64];
                    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", tm);
                    saveTime = QString::fromUtf8(buf);
                } catch (...) {}
                docPath = QString::fromStdWString(path.wstring());
            }
        }
        main_window_->EnterStatusIndicator(saved, saveTime, docPath); });

    QObject::connect(main_window_, &MainWindow::StatusIndicatorClosed,
                     main_window_, &MainWindow::ExitStatusIndicator);

    auto_save_timer_ = new QTimer(this);
    auto_save_timer_->setSingleShot(true);
    QObject::connect(auto_save_timer_, &QTimer::timeout,
                     this, &AppCore::OnAutoSaveTimeout);
    QObject::connect(editor_view_, &EditorView::ContentChanged,
                     this, &AppCore::OnContentChangedForAutoSave);
}

void AppCore::InitPreview()
{
    KB_LOG_INFO("InitPreview: begin");

    preview_manager_ = new PreviewManager(this);
    KB_LOG_INFO("InitPreview: PreviewManager created");

    preview_manager_->setTextProvider([this]() -> QString
                                      { return editor_view_ ? editor_view_->text() : QString(); });

    preview_manager_->setUtf8TextProvider([this]() -> QByteArray
                                          {
        if (!editor_view_) return QByteArray();
        auto* sci = editor_view_->GetSourceEditor()->scintilla();
        int len = sci->SendScintilla(QsciScintillaBase::SCI_GETLENGTH);
        QByteArray utf8(len + 1, Qt::Uninitialized);
        sci->SendScintilla(QsciScintillaBase::SCI_GETTEXT, len + 1, utf8.data());
        utf8.resize(len);
        return utf8; });
    KB_LOG_INFO("InitPreview: text provider set, editor_view_={}", (void *)editor_view_);

    QObject::connect(editor_view_, &EditorView::ContentChanged,
                     this, [this]()
                     {
                if (preview_manager_ && preview_manager_->isActive()) {
                    preview_manager_->onContentChanged();
                } });

    QObject::connect(editor_view_, &EditorView::PreviewToggleRequested,
                     this, &AppCore::TogglePreview);
    KB_LOG_INFO("InitPreview: PreviewToggleRequested signal connected to TogglePreview slot");

    KB_LOG_INFO("InitPreview: completed, preview_manager_={}", (void *)preview_manager_);
}

void AppCore::InitTray()
{
    tray_manager_ = new TrayManager(main_window_);
    tray_manager_->Show();

    tray_manager_->SetAlwaysOnTopChecked(config_manager_->IsAlwaysOnTop());

    QObject::connect(tray_manager_, &TrayManager::ToggleWindowRequested,
                     qApp, [this]()
                     { ToggleWindowVisibility(); });
    QObject::connect(tray_manager_, &TrayManager::AutoStartToggled,
                     qApp, [this]()
                     { ToggleAutoStart(); });
    QObject::connect(tray_manager_, &TrayManager::AlwaysOnTopToggled,
                     qApp, [this](bool enabled)
                     {
                main_window_->SetAlwaysOnTop(enabled);
                config_manager_->SetAlwaysOnTop(enabled); });
    QObject::connect(tray_manager_, &TrayManager::ExitRequested,
                     qApp, &QApplication::quit);
}

void AppCore::InitHotkeys()
{
    hotkey_manager_ = new HotkeyManager(main_window_);

    bool ok = hotkey_manager_->RegisterHotkey(1, Qt::Key_Z, Qt::AltModifier);
    if (!ok)
    {
        qDebug() << "Failed to register Alt+Z hotkey";
    }

    QObject::connect(hotkey_manager_, &HotkeyManager::HotkeyPressed,
                     qApp, [this](int id)
                     {
        if (id == 1) {
            ToggleWindowVisibility();
        } });
}

void AppCore::InitClipboard()
{
    KB_LOG_INFO("InitClipboard: begin");

    clipboard_store_ = new ClipboardStore(
        QCoreApplication::applicationDirPath() + "/clipboard_data");
    clipboard_store_->SetMaxEntries(config_manager_->GetClipboardMaxEntries());
    clipboard_store_->SetHistoryDays(config_manager_->GetClipboardHistoryDays());
    clipboard_store_->SetFileMaxLines(config_manager_->GetClipboardFileMaxLines());
    clipboard_store_->Load();

    QObject::connect(config_manager_, &ConfigManager::ClipboardMaxEntriesChanged,
                     this, [this](int max)
                     {
        if (clipboard_store_) {
            clipboard_store_->SetMaxEntries(max);
        } });
    QObject::connect(config_manager_, &ConfigManager::ClipboardHistoryDaysChanged,
                     this, [this](int days)
                     {
        if (clipboard_store_) {
            clipboard_store_->SetHistoryDays(days);
        } });
    QObject::connect(config_manager_, &ConfigManager::ClipboardFileMaxLinesChanged,
                     this, [this](int lines)
                     {
        if (clipboard_store_) {
            clipboard_store_->SetFileMaxLines(lines);
        } });

    clipboard_monitor_ = new ClipboardMonitor(this);
    QObject::connect(clipboard_monitor_, &ClipboardMonitor::EntryCaptured,
                     clipboard_store_, &ClipboardStore::Append);
    clipboard_monitor_->SetEnabled(config_manager_->IsClipboardMonitorEnabled());

    clipboard_panel_ = new ClipboardPanel();
    clipboard_panel_->SetStore(clipboard_store_);
    clipboard_panel_->SetMonitor(clipboard_monitor_);
    clipboard_panel_->SetTrayIcon(tray_manager_ ? tray_manager_->GetTrayIcon() : nullptr);
    clipboard_panel_->hide();

    QObject::connect(tray_manager_, &TrayManager::ClipboardPanelToggleRequested,
                     this, &AppCore::ToggleClipboardPanel);

    QObject::connect(tray_manager_, &TrayManager::ClipboardMonitoringToggled,
                     this, [this](bool enabled)
                     {
        if (!clipboard_monitor_) return;
        clipboard_monitor_->SetEnabled(!enabled);
        config_manager_->SetClipboardMonitorEnabled(!enabled);
        config_manager_->MarkDirty(); });

    QObject::connect(tray_manager_, &TrayManager::ClipboardClearRequested,
                     this, [this]()
                     {
        if (!clipboard_store_) return;
        int ret = QMessageBox::question(main_window_, "KBQuick",
            QString::fromUtf8("确定清空全部剪贴板历史？（%1 条）").arg(clipboard_store_->Count()));
        if (ret == QMessageBox::Yes) {
            clipboard_store_->Clear();
        } });

    QObject::connect(main_window_, &MainWindow::WindowShown,
                     this, [this]()
                     {
        if (clipboard_panel_ && clipboard_panel_->IsPanelVisible()) {
            clipboard_panel_->HidePanel();
        } });

    clipboard_monitor_->Start();

    KB_LOG_INFO("InitClipboard: completed, entries={}", clipboard_store_->Count());
}

void AppCore::ToggleClipboardPanel()
{
    if (!clipboard_panel_)
        return;
    if (clipboard_panel_->IsPanelVisible())
    {
        clipboard_panel_->HidePanel();
    }
    else
    {
        clipboard_panel_->ShowPanel();
    }
}
