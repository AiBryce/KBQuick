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
#include <QFile>
#include <ctime>
#include <QDateTime>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QInputDialog>
#include <QFileInfo>
#include <QPushButton>
#include <QLocale>
#include <QImage>
#include <system_error>
#include <optional>

namespace
{
    // 保存失败后的自动重试间隔
    constexpr int kAutoSaveRetryMs = 3000;

    // 检查文档名（不含扩展名）能否作为 Windows 文件夹名，不能时返回原因。
    // 不允许路径分隔符，也就保证重命名不会把文档移出所在目录（如输入 "..\x"）
    QString ValidateDocumentName(const QString &stem)
    {
        if (stem.trimmed().isEmpty())
            return QString::fromUtf8("文件名不能为空。");

        static const QString kInvalidChars = QStringLiteral("\\/:*?\"<>|");
        for (const QChar c : stem)
        {
            if (c.unicode() < 0x20 || kInvalidChars.contains(c))
                return QString::fromUtf8("文件名不能包含以下字符：\\ / : * ? \" < > |");
        }

        // CON、NUL、COM1 等是保留设备名，带扩展名（如 CON.kbqnote）同样不能使用
        static const QStringList kReserved = {
            "CON", "PRN", "AUX", "NUL",
            "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
        const QString device = stem.section(QLatin1Char('.'), 0, 0).trimmed();
        if (kReserved.contains(device, Qt::CaseInsensitive))
            return QString::fromUtf8("“%1”是 Windows 保留的设备名，不能用作文件名。").arg(device);

        return QString();
    }
}

AppCore::AppCore()
    : main_window_(nullptr), editor_view_(nullptr), current_doc_(nullptr), tray_manager_(nullptr), hotkey_manager_(nullptr), config_manager_(nullptr), preview_manager_(nullptr), single_lock_(nullptr), is_running_(false)
{
    image_save_pool_.setMaxThreadCount(1);
}

AppCore::~AppCore()
{
    Shutdown();

    // 在这里而不是 Shutdown() 里释放窗口：Shutdown 可能在 Windows 注销消息的处理过程中
    // （主窗口自己的窗口过程里）经 aboutToQuit 调用，那时删除窗口不安全。
    // 析构发生在 exec() 返回之后。删除 MainWindow 会一并释放 TrayManager 和 HotkeyManager（注销全局热键）
    if (main_window_)
    {
        main_window_->SetAppCore(nullptr); // 析构过程中不再回调 AppCore
        delete main_window_;
        main_window_ = nullptr;
        editor_view_ = nullptr;
        tray_manager_ = nullptr;
        hotkey_manager_ = nullptr;
    }
    delete current_doc_;
    current_doc_ = nullptr;
}

bool AppCore::Start()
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
        // 事件循环尚未启动，QApplication::quit() 在这里不起作用；返回 false 让 main() 直接退出
        return false;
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
                    return false;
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
        return false;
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
        // 开机时工作文档可能暂时不可用（网络盘、同步盘、U 盘尚未挂载）。
        // 没能打开时停在欢迎界面：呼出窗口后点击会重新尝试打开，
        // 不会让用户在一个无处保存的空文档里输入。开机静默启动，这里不弹错误框。
        bool opened = false;
        if (config_manager_->HasWorkDocument())
        {
            opened = OpenDocument(std::filesystem::path(config_manager_->GetWorkDocument().toStdWString()),
                                  /*showErrors=*/false);
        }
        if (!opened)
        {
            KB_LOG_WARN("AppCore::Start: work document not opened in autostart mode, showing home");
            editor_view_->ShowHome();
        }
        // 从未显示过的窗口还没有原生窗口句柄，收不到 Windows 注销/关机消息，
        // Qt 也就不会发出 aboutToQuit。这里提前创建句柄（不会显示窗口）。
        (void)main_window_->winId();
    }
    else
    {
        KB_LOG_INFO("AppCore::Start: normal mode, showing main window");
        main_window_->show();
        main_window_->raise();
        main_window_->activateWindow();
        editor_view_->ShowHome();
    }

    // Windows 注销/关机时，进程可能在 exec() 返回之前就被结束，析构函数来不及执行。
    // Qt 文档建议把清理代码连接到 aboutToQuit；Shutdown() 可重复调用，析构时再次调用会直接返回。
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, this, &AppCore::Shutdown);

    KB_LOG_INFO("AppCore::Start: completed successfully");
    return true;
}

void AppCore::Shutdown()
{
    if (!is_running_)
        return;
    is_running_ = false;

    // 等后台把粘贴的图片写完再退出，否则文档里的引用可能指向空的或写了一半的文件
    image_save_pool_.waitForDone();

    try
    {
        SaveCurrentDocument();
    }
    catch (...)
    {
    }

    // 退出前再记一次光标位置，必须在 SaveNow() 之前，否则这次修改赶不上写盘。
    // 从托盘退出时窗口通常已隐藏并采过，重复调用不会产生写盘
    RecordCursorPosition();

    if (config_manager_)
    {
        // 从托盘退出时窗口通常已隐藏；隐藏的窗口仍保留最后的位置和大小，照样记录。
        // 最小化时 pos()/size() 不是正常状态下的值，这种情况不记录。
        if (main_window_ && !main_window_->isMinimized())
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

    // 托盘图标只有在隐藏或 QSystemTrayIcon 析构时才会从通知区域移除。
    // 以前 MainWindow（托盘的父对象）从不释放，退出后托盘里会残留图标，直到鼠标划过才消失
    if (tray_manager_)
    {
        tray_manager_->Hide();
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

    return ConfigManager::NormalizePath(QString::fromStdWString(path.wstring()));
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
    // 复制大文件时界面会暂时无响应，显示等待光标提示正在处理
    QApplication::setOverrideCursor(Qt::WaitCursor);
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

        // 方括号和反斜杠在链接文字里有特殊含义（如 "a]b" 会提前结束 alt 文本），需要转义
        QString title = QFileInfo(file).completeBaseName();
        title.replace(QLatin1Char('\\'), QLatin1String("\\\\"))
            .replace(QLatin1Char('['), QLatin1String("\\["))
            .replace(QLatin1Char(']'), QLatin1String("\\]"));
        // 图片与视频写法完全一致：![标题](引用)
        // 视频与否由渲染阶段按 src 扩展名推断，此处无需区分
        lines << QStringLiteral("![%1](%2)").arg(title, ref);
    }
    QApplication::restoreOverrideCursor();

    if (lines.isEmpty())
        return;
    editor_view_->GetSourceEditor()->insertMarkdown(lines.join(QLatin1Char('\n')));
}

void AppCore::OnImagePasted(const QByteArray &encoded, const QString &suffix, const QImage &image)
{
    if (!editor_view_ || editor_view_->GetSourceEditor()->isReadOnly())
        return;
    if (encoded.isEmpty() && image.isNull())
        return;
    const QString bundleDir = GetCurrentDocumentPath();
    if (bundleDir.isEmpty())
        return;

    // 剪贴板里有已编码的图片时保留原格式，只有位图时存为 PNG
    const QString ext = encoded.isEmpty() ? QStringLiteral("png") : suffix;
    QString error;
    const QString target = AssetImporter::reservePastedImage(bundleDir, ext, &error);
    if (target.isEmpty())
    {
        KB_LOG_ERROR("OnImagePasted: reserve failed, error={}", error.toStdString());
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("无法保存粘贴的图片。\n\n原因：%1").arg(error));
        return;
    }

    // 先计数再插入：插入引用会触发"内容已修改"，色块要直接显示橙色而不是先闪一下红色
    ++pending_image_saves_;
    const QString title = QFileInfo(target).completeBaseName();
    editor_view_->GetSourceEditor()->insertMarkdown(
        QStringLiteral("![%1](%2)").arg(title, AssetImporter::referenceInBundle(target, bundleDir)));
    RefreshIndicator();

    // 写文件（只有位图时还要编码 PNG，大图可能要几百毫秒）放到后台线程，界面不卡顿。
    // QImage、QByteArray 是隐式共享的，按值传给后台线程是安全的；写完后回到界面线程更新状态。
    // Shutdown() 会先等后台写完，所以这里的 this 在后台任务结束前一直有效
    image_save_pool_.start([this, target, encoded, image]()
                           {
        QString writeError;
        const bool ok = AssetImporter::writePastedImage(target, encoded, image, &writeError);
        QMetaObject::invokeMethod(this, [this, target, ok, writeError]()
                                  { OnPastedImageSaved(target, ok, writeError); },
                                  Qt::QueuedConnection); });
}

void AppCore::OnPastedImageSaved(const QString &path, bool ok, const QString &error)
{
    if (pending_image_saves_ > 0)
        --pending_image_saves_;
    RefreshIndicator();

    if (ok)
    {
        // 预览可能在图片写完之前就已刷新（当时显示为破图），写完后再刷新一次
        if (preview_manager_ && preview_manager_->isActive())
            preview_manager_->onContentChanged();
        return;
    }

    const QString file = QDir::toNativeSeparators(path);
    KB_LOG_ERROR("OnPastedImageSaved: write failed, path={}, error={}",
                 file.toStdString(), error.toStdString());
    if (!is_running_)
        return;

    // 结果是异步到达的，用非模态提示框，不打断正在进行的输入
    auto *box = new QMessageBox(QMessageBox::Warning, "KBQuick",
                                QString::fromUtf8("粘贴的图片保存失败，文档中刚插入的引用找不到这个文件。\n\n"
                                                  "文件：%1\n原因：%2\n\n请删除这条引用后重新粘贴。")
                                    .arg(file, error),
                                QMessageBox::Ok, main_window_);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

void AppCore::RefreshIndicator()
{
    if (!main_window_)
        return;

    Document *doc = current_doc_;
    if (!doc && editor_view_)
        doc = editor_view_->GetDocument();

    // 优先级：保存失败（红）> 粘贴的图片在后台保存（橙，表示等待）> 有未保存修改（红）> 已保存（绿）
    QColor color("#4caf50");
    if (!last_save_error_.isEmpty())
        color = QColor("#f44336");
    else if (pending_image_saves_ > 0)
        color = QColor("#ff9800");
    else if (doc && doc->IsDirty())
        color = QColor("#f44336");
    main_window_->SetIndicatorColor(color);
}

void AppCore::OnEnterEditor()
{
    // 只有成功打开了文档才进入编辑器；没有文档时输入的内容无处保存。
    // 打开失败时停留在欢迎界面，再次点击会重新尝试。
    if (!current_doc_ && !InitWorkDirectory())
        return;

    editor_view_->ShowEditor();
}

bool AppCore::InitWorkDirectory()
{

    if (config_manager_->HasWorkDocument())
    {
        auto path = std::filesystem::path(config_manager_->GetWorkDocument().toStdWString());
        if (DocumentInitializer::IsValidNoteBundle(path))
        {
            // 读取失败时 OpenDocument 已提示原因
            return OpenDocument(path);
        }
    }

    QString dir = QFileDialog::getExistingDirectory(main_window_, "选择工作目录");
    if (dir.isEmpty())
    {
        QApplication::quit();
        return false;
    }

    auto workDir = std::filesystem::path(dir.toStdWString());
    return CreateNewNoteInDirectory(workDir);
}

bool AppCore::CreateNewNoteInDirectory(const std::filesystem::path &dir)
{
    const QString qDir = QString::fromStdWString(dir.wstring());
    const QString ext = QLatin1String(DocumentInitializer::kBundleExtension);

    // 直接检查每个候选路径是否已存在（包括隐藏目录和同名文件）；
    // 全部被占用时报错，绝不复用已存在的名称
    QString title;
    for (int i = 0; i < 1000 && title.isEmpty(); ++i)
    {
        const QString candidate = (i == 0) ? QString::fromUtf8("未命名文档")
                                           : QString::fromUtf8("未命名文档%1").arg(i);
        if (!QFileInfo::exists(qDir + QLatin1Char('/') + candidate + ext))
            title = candidate;
    }
    if (title.isEmpty())
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("创建文档失败:\n工作目录中的“未命名文档”已达上限，请先重命名或整理后再试。"));
        return false;
    }

    try
    {
        // 目标已存在或任一步写入失败时抛出异常，不会覆盖已有文档
        auto path = DocumentInitializer::CreateNoteBundle(dir, title.toStdWString());
        if (!OpenDocument(path))
            return false;
        config_manager_->SetWorkDocument(
            QString::fromStdWString(path.wstring()));
        config_manager_->MarkDirty();
        return true;
    }
    catch (const std::exception &e)
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString("创建文档失败:\n%1").arg(e.what()));
        return false;
    }
}

bool AppCore::OpenDocument(const std::filesystem::path &note_path, bool showErrors)
{

    if (!DocumentInitializer::IsValidNoteBundle(note_path))
        return false;

    // 马上要替换当前文档，先把它停留的位置记下来；首次启动时还没有当前文档，这里直接跳过
    RecordCursorPosition();

    const QString docPath = QString::fromStdWString(note_path.wstring());

    // 先读取内容，成功后才替换当前文档。读取失败绝不能当作空文档打开：
    // 否则用户一输入，自动保存就会用空内容覆盖原来的 content.md。
    std::filesystem::path content_path = note_path / "content.md";
    QString loadError;
    std::optional<std::string> content = DocumentLoader::Load(content_path, &loadError);
    if (!content)
    {
        const QString contentFile = QDir::toNativeSeparators(QString::fromStdWString(content_path.wstring()));
        KB_LOG_ERROR("OpenDocument: failed to read {}, error={}",
                     contentFile.toStdString(), loadError.toStdString());
        if (showErrors)
        {
            QMessageBox::warning(main_window_, "KBQuick",
                                 QString::fromUtf8("无法读取文档内容，已取消打开。\n\n文件：%1\n原因：%2")
                                     .arg(contentFile, loadError));
        }
        return false;
    }

    // 非 UTF-8 文件（GBK、UTF-16）先转换为 UTF-8 再交给编辑器，保存时以 UTF-8 写回
    QString originalEncoding;
    const std::string utf8Content = DocumentLoader::ToUtf8(*content, &originalEncoding);

    auto *doc = new Document();
    doc->SetPath(note_path);
    doc->LoadContent(utf8Content);

    if (current_doc_)
    {
        delete current_doc_;
    }
    current_doc_ = doc;

    // 新打开的文档没有保存失败记录
    last_save_error_.clear();
    save_failure_notified_ = false;

    if (editor_view_)
    {
        editor_view_->SetDocument(doc);
    }

    if (main_window_)
    {
        QString name = QString::fromStdWString(note_path.filename().wstring());
        main_window_->UpdateStatusInfo(name, 0, 0);
        RefreshIndicator();
    }

    // 写入内容后光标停在开头，这里回到上次离开时的位置。放在 UpdateStatusInfo 之后：
    // 还原会发出 cursorPositionChanged，让底栏行列号跟着刷新，先设状态会被覆盖成 0:0
    RestoreCursorPosition(docPath);

    if (preview_manager_)
    {
        preview_manager_->setDocumentPath(GetCurrentDocumentPath());
    }

    config_manager_->AddRecentFile(docPath);
    config_manager_->MarkDirty();

    // 记录 content.md 当前在磁盘上的状态，用来发现之后在 KBQuick 之外发生的修改
    RememberDiskState();

    if (!originalEncoding.isEmpty())
    {
        KB_LOG_WARN("OpenDocument: content.md is not UTF-8, decoded as {}", originalEncoding.toStdString());
        if (showErrors)
        {
            QMessageBox::information(main_window_, "KBQuick",
                                     QString::fromUtf8("content.md 不是 UTF-8 编码（检测为：%1），已按该编码读取。\n"
                                                       "编辑后保存时将以 UTF-8 编码写入。")
                                         .arg(originalEncoding));
        }
    }
    return true;
}

void AppCore::RecordCursorPosition()
{
    if (!config_manager_ || !editor_view_)
        return;

    const QString docPath = GetCurrentDocumentPath();
    if (docPath.isEmpty())
        return;

    auto *sci = editor_view_->GetSourceEditor()->scintilla();
    int line = 0;
    int col = 0;
    sci->getCursorPosition(&line, &col);
    config_manager_->SetRecentCursorPosition(docPath, line, col);
}

void AppCore::RestoreCursorPosition(const QString &docPath)
{
    if (!config_manager_ || !editor_view_)
        return;

    const std::optional<QPoint> saved = config_manager_->GetRecentCursorPosition(docPath);
    if (!saved)
        return;

    auto *sci = editor_view_->GetSourceEditor()->scintilla();

    // 内容可能被其他程序改过，行数和行宽都可能变小：按当前文本钳位，
    // 位置偏一点可以接受，但不能把光标放到越界的行列上
    const int line = qBound(0, saved->x(), qMax(0, sci->lines() - 1));
    QString lineText = sci->text(line);
    while (lineText.endsWith(QLatin1Char('\n')) || lineText.endsWith(QLatin1Char('\r')))
        lineText.chop(1);

    sci->setCursorPosition(line, qBound(0, saved->y(), static_cast<int>(lineText.size())));
    // 只保证该行可见，不改变用户的滚动位置
    sci->ensureLineVisible(line);
}

bool AppCore::SaveCurrentDocument()
{
    Document *doc = current_doc_;
    if (!doc && editor_view_)
    {
        doc = editor_view_->GetDocument();
    }
    if (!doc)
        return true;

    if (!doc->IsDirty())
        return true;

    // 没有路径的只可能是尚未打开任何文档时的占位文档，没有可保存的位置。
    // 编辑器只在成功打开文档后才可输入，所以这里不应出现有修改的占位文档。
    auto path = doc->GetPath();
    if (path.empty())
    {
        KB_LOG_WARN("SaveCurrentDocument: dirty document without path, nothing to save");
        return true;
    }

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
    QString saveError;

    // content.md 在 KBQuick 之外被修改过（同步盘、其他编辑器）：直接保存会覆盖那些修改。
    // 先把磁盘上的版本另存一份，再写入当前内容，两边的修改都不会丢；备份失败就不保存
    QString externalBackup;
    if (doc == current_doc_ && DiskChangedExternally())
    {
        QString backupError;
        externalBackup = BackupExternalVersion(&backupError);
        if (!externalBackup.isEmpty())
        {
            // 外部版本已备份：记下当前磁盘状态。否则随后的保存一旦失败，
            // 每次自动重试都会再备份一份
            RememberDiskState();
        }
        else
        {
            saveError = QString::fromUtf8("文件已在 KBQuick 之外被修改，但无法备份那个版本（%1），"
                                          "为避免覆盖已暂停保存。")
                            .arg(backupError);
        }
    }

    if (!saveError.isEmpty() || !saver.Save(content_path, output_text, &saveError))
    {
        // 保存失败：保持未保存状态（色块保持红色），不更新 meta.json，稍后自动重试
        const QString contentFile = QDir::toNativeSeparators(QString::fromStdWString(content_path.wstring()));
        if (saveError.isEmpty())
            saveError = QString::fromUtf8("未知错误");
        last_save_error_ = QString::fromUtf8("文件：%1\n原因：%2").arg(contentFile, saveError);
        KB_LOG_ERROR("SaveCurrentDocument: save failed, path={}, error={}",
                     contentFile.toStdString(), saveError.toStdString());

        RefreshIndicator(); // last_save_error_ 已设置，色块为红色
        // 关闭流程中（is_running_ 已为 false）不再安排重试
        if (is_running_ && auto_save_timer_)
        {
            auto_save_timer_->start(kAutoSaveRetryMs);
        }
        return false;
    }
    last_save_error_.clear();
    save_failure_notified_ = false;
    if (doc == current_doc_)
        RememberDiskState();

    if (!externalBackup.isEmpty())
    {
        KB_LOG_WARN("SaveCurrentDocument: content.md was modified externally, backup={}",
                    externalBackup.toStdString());
        // 关闭流程中事件循环已结束，提示框无法显示；副本文件照样保留
        if (is_running_)
        {
            auto *box = new QMessageBox(QMessageBox::Information, "KBQuick",
                                        QString::fromUtf8("content.md 在 KBQuick 之外被修改过。\n\n"
                                                          "KBQuick 已保存你当前的内容，被修改的版本另存为：\n%1")
                                            .arg(externalBackup),
                                        QMessageBox::Ok, main_window_);
            box->setAttribute(Qt::WA_DeleteOnClose);
            box->open();
        }
    }

    try
    {
        DocumentMeta meta = MetaJson::Load(path / "meta.json");
        meta.updated_at = std::time(nullptr);
        MetaJson::Save(path / "meta.json", meta);
    }
    catch (...)
    {
    }

    // 保存不改变文档名，也不应把底栏的行列号重置为"行 1, 列 0"
    doc->MarkClean();

    RefreshIndicator();
    return true;
}

bool AppCore::SaveBeforeSwitch()
{
    if (SaveCurrentDocument())
        return true;

    // 保存失败时继续切换会丢弃编辑器里未保存的修改，所以取消本次操作
    save_failure_notified_ = true;
    QMessageBox::warning(main_window_, "KBQuick",
                         QString::fromUtf8("当前文档保存失败，已取消本次操作，以免丢失未保存的修改。\n\n%1")
                             .arg(last_save_error_));
    return false;
}

void AppCore::OnExitRequested()
{
    if (!SaveCurrentDocument())
    {
        // 退出会丢弃未保存的修改，保存失败时由用户决定
        QMessageBox box(QMessageBox::Warning, "KBQuick",
                        QString::fromUtf8("当前文档保存失败，现在退出会丢失未保存的修改。\n\n%1")
                            .arg(last_save_error_),
                        QMessageBox::NoButton, main_window_);
        QPushButton *quitBtn = box.addButton(QString::fromUtf8("仍然退出"), QMessageBox::DestructiveRole);
        QPushButton *cancelBtn = box.addButton(QString::fromUtf8("取消"), QMessageBox::RejectRole);
        box.setDefaultButton(cancelBtn);
        box.exec();
        if (box.clickedButton() != quitBtn)
            return;
    }
    QApplication::quit();
}

void AppCore::RememberDiskState()
{
    disk_size_ = -1;
    disk_mtime_ = QDateTime();
    if (!current_doc_)
        return;
    const QFileInfo fi(QString::fromStdWString((current_doc_->GetPath() / "content.md").wstring()));
    if (!fi.exists())
        return;
    disk_size_ = fi.size();
    disk_mtime_ = fi.lastModified();
}

bool AppCore::DiskChangedExternally() const
{
    if (!current_doc_ || disk_size_ < 0)
        return false;
    const QFileInfo fi(QString::fromStdWString((current_doc_->GetPath() / "content.md").wstring()));
    // 文件被删除时保存会重新创建它，不存在需要保留的外部版本
    if (!fi.exists())
        return false;
    return fi.size() != disk_size_ || fi.lastModified() != disk_mtime_;
}

QString AppCore::BackupExternalVersion(QString *error)
{
    if (!current_doc_)
        return QString();
    const QString contentFile = QString::fromStdWString((current_doc_->GetPath() / "content.md").wstring());
    const QString dir = QFileInfo(contentFile).absolutePath();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));

    QString target = dir + QStringLiteral("/content.external-%1.md").arg(stamp);
    for (int i = 1; QFileInfo::exists(target); ++i)
        target = dir + QStringLiteral("/content.external-%1-%2.md").arg(stamp).arg(i);

    QFile source(contentFile);
    if (!source.copy(target))
    {
        if (error)
            *error = source.errorString();
        return QString();
    }
    return QDir::toNativeSeparators(target);
}

void AppCore::CheckExternalChange()
{
    // 有未保存修改时不自动重载（会丢掉这些修改），留给保存时处理：先备份外部版本再保存
    if (!current_doc_ || !editor_view_ || current_doc_->IsDirty() || !DiskChangedExternally())
        return;
    ReloadCurrentDocumentFromDisk();
}

void AppCore::ReloadCurrentDocumentFromDisk()
{
    const std::filesystem::path content_path = current_doc_->GetPath() / "content.md";
    QString loadError;
    std::optional<std::string> raw = DocumentLoader::Load(content_path, &loadError);
    if (!raw)
    {
        // 可能正被其他程序替换，下次窗口激活时再试
        KB_LOG_WARN("ReloadCurrentDocumentFromDisk: read failed, error={}", loadError.toStdString());
        return;
    }

    auto *sci = editor_view_->GetSourceEditor()->scintilla();
    int line = 0;
    int col = 0;
    sci->getCursorPosition(&line, &col);
    const int firstVisible = sci->firstVisibleLine();

    // 先去掉文本提供者，否则 Text() 返回的是编辑器里的旧内容而不是刚读到的内容
    current_doc_->SetTextProvider(nullptr);
    current_doc_->LoadContent(DocumentLoader::ToUtf8(*raw));
    editor_view_->SetDocument(current_doc_);

    // 尽量回到原来的位置
    line = qBound(0, line, qMax(0, sci->lines() - 1));
    QString lineText = sci->text(line);
    while (lineText.endsWith(QLatin1Char('\n')) || lineText.endsWith(QLatin1Char('\r')))
        lineText.chop(1);
    sci->setCursorPosition(line, qBound(0, col, static_cast<int>(lineText.size())));
    sci->setFirstVisibleLine(firstVisible);

    RefreshIndicator();
    if (preview_manager_)
        preview_manager_->setDocumentPath(GetCurrentDocumentPath()); // 预览开启时刷新
    RememberDiskState();
    KB_LOG_INFO("ReloadCurrentDocumentFromDisk: reloaded externally modified content.md");
}

void AppCore::CreateNewDocumentInWorkDir()
{
    if (!SaveBeforeSwitch())
        return;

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
    if (!SaveBeforeSwitch())
        return;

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

    // 打开成功后才把它设为工作文档，读取失败时保持原工作文档不变
    if (!OpenDocument(docPath))
        return;
    config_manager_->SetWorkDocument(dir);
    config_manager_->MarkDirty();
}

void AppCore::SetNewWorkDirectory()
{
    if (!SaveBeforeSwitch())
        return;

    QString dir = QFileDialog::getExistingDirectory(main_window_, "选择新的工作目录");
    if (dir.isEmpty())
        return;

    auto workDir = std::filesystem::path(dir.toStdWString());
    CreateNewNoteInDirectory(workDir);
}

void AppCore::RenameCurrentDocument(const QString &filePath, const QString &newName)
{
    // 全程用 Qt 的正斜杠路径：std::filesystem 的 operator/ 会拼出 "D:/Notes\新名.kbqnote"，
    // 与列表里的写法不一致，导致最近文件重复、高亮失效
    const QString oldPathQ = ConfigManager::NormalizePath(filePath);
    const QFileInfo oldInfo(oldPathQ);
    if (!oldInfo.exists())
        return;

    // 后台线程按绝对路径写粘贴的图片；这时改名，图片会写到已不存在的旧路径而丢失
    if (pending_image_saves_ > 0)
    {
        QMessageBox::information(main_window_, "KBQuick",
                                 QString::fromUtf8("还有粘贴的图片正在后台保存（底栏色块为橙色），请稍后再重命名。"));
        return;
    }

    // 分出扩展名再校验；保留用户写的 .kbqnote / .note（统一为小写，否则不被识别为文档），没有则补上
    QString stem = newName.trimmed();
    QString ext = QLatin1String(DocumentInitializer::kBundleExtension);
    if (stem.endsWith(QLatin1String(".kbqnote"), Qt::CaseInsensitive))
        stem.chop(8);
    else if (stem.endsWith(QLatin1String(".note"), Qt::CaseInsensitive))
    {
        stem.chop(5);
        ext = QStringLiteral(".note");
    }
    const QString invalidReason = ValidateDocumentName(stem);
    if (!invalidReason.isEmpty())
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("无法重命名为“%1”：\n%2").arg(newName, invalidReason));
        return;
    }

    const QString newPathQ = ConfigManager::NormalizePath(oldInfo.absoluteDir().filePath(stem + ext));
    if (newPathQ == oldPathQ)
        return;

    // 只改大小写（如 note → Note）时新旧路径指向同一个文件夹，exists() 为真但不算重名
    const bool caseOnly = ConfigManager::SamePath(newPathQ, oldPathQ);
    if (!caseOnly && QFileInfo::exists(newPathQ))
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("文档 \"%1\" 已存在").arg(QFileInfo(newPathQ).fileName()));
        return;
    }

    std::error_code ec;
    std::filesystem::rename(std::filesystem::path(oldPathQ.toStdWString()),
                            std::filesystem::path(newPathQ.toStdWString()), ec);
    if (ec)
    {
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("重命名失败:\n%1").arg(QString::fromLocal8Bit(ec.message())));
        return;
    }

    // 光标位置是按旧路径记的：先补采当前值（此时 current_doc_ 的路径还是旧的），
    // 再把条目迁到新路径；后面的 RemoveRecentFile/AddRecentFile 只动最近列表
    RecordCursorPosition();
    config_manager_->MoveRecentCursor(oldPathQ, newPathQ);

    config_manager_->RemoveRecentFile(oldPathQ);
    config_manager_->AddRecentFile(newPathQ);

    const bool isCurrent = current_doc_ &&
                           ConfigManager::SamePath(QString::fromStdWString(current_doc_->GetPath().wstring()), oldPathQ);

    // 被重命名的是工作文档（不一定是当前打开的文档）或当前文档时，都要更新工作文档路径，
    // 否则下次启动找不到工作文档
    if (isCurrent || ConfigManager::SamePath(config_manager_->GetWorkDocument(), oldPathQ))
        config_manager_->SetWorkDocument(newPathQ);
    config_manager_->MarkDirty();

    if (isCurrent)
    {
        current_doc_->SetPath(std::filesystem::path(newPathQ.toStdWString()));
        // 只有当前文档被重命名时才更新底栏文件名（且不改动行列号）
        if (main_window_)
            main_window_->SetDocumentName(QFileInfo(newPathQ).fileName());
        // 预览页的 <base href> 指向文档目录，不更新的话预览里的图片会失效
        if (preview_manager_)
            preview_manager_->setDocumentPath(newPathQ);
    }

    if (main_window_)
    {
        main_window_->UpdateFileManagementLists(
            GetWorkDirectoryFiles(),
            config_manager_->GetRecentFiles(),
            GetCurrentDocumentPath());
        main_window_->SetFileManagementSelection(newPathQ);
    }
}

void AppCore::OnContentChangedForAutoSave()
{
    if (auto_save_timer_)
    {
        auto_save_timer_->start(500);
    }

    // 文档刚被标记为有修改：红色（有图片在后台保存时保持橙色）
    RefreshIndicator();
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

    if (SaveCurrentDocument() || save_failure_notified_)
        return;

    // 自动保存（含失败后的重试）在同一轮连续失败中只提示一次。
    // 用 open() 显示非模态提示框，不在定时器回调里嵌套事件循环。
    save_failure_notified_ = true;
    auto *box = new QMessageBox(QMessageBox::Warning, "KBQuick",
                                QString::fromUtf8("自动保存失败，修改尚未写入磁盘。\n\n%1\n\n"
                                                  "KBQuick 会每 %2 秒自动重试，保存成功前底栏色块保持红色。")
                                    .arg(last_save_error_, QString::number(kAutoSaveRetryMs / 1000)),
                                QMessageBox::Ok, main_window_);
    box->setAttribute(Qt::WA_DeleteOnClose);
    box->open();
}

void AppCore::ToggleWindowVisibility()
{
    if (!main_window_)
        return;

    // 最小化的窗口在 Qt 看来仍是"可见"的，这种情况应恢复窗口而不是隐藏
    if (main_window_->isVisible() && !main_window_->isMinimized())
    {
        main_window_->hide();
    }
    else
    {
        if (main_window_->isMinimized())
            main_window_->showNormal();
        else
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
        QString fullPath = ConfigManager::NormalizePath(dir.absoluteFilePath(entry));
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

    // 媒体文件拖拽/粘贴：EditorView 仅转发，编排逻辑在 AppCore。
    // 用队列连接：拖放的 dropEvent 先返回，再弹窗、复制文件；
    // 否则拖放源（资源管理器）要一直等到弹窗关闭、大文件复制完才恢复响应。
    QObject::connect(editor_view_, &EditorView::mediaFilesDropped,
                     this, &AppCore::OnMediaFilesDropped, Qt::QueuedConnection);

    // 粘贴剪贴板里的图片数据：直接连接，处理过程只预留文件名并插入引用，写文件在后台线程
    QObject::connect(editor_view_, &EditorView::imagePasted,
                     this, &AppCore::OnImagePasted);

    QObject::connect(editor_view_, &EditorView::EnterEditorRequested,
                     this, &AppCore::OnEnterEditor);

    // 切回窗口时检查 content.md 是否被其他程序修改过（没有本地修改时自动重载）
    QObject::connect(main_window_, &MainWindow::Activated,
                     this, &AppCore::CheckExternalChange);

    // 窗口失去焦点（Alt+Tab、打开对话框、跳去浏览器预览）时记下光标位置。
    // 采集是幂等的，重复触发不会写盘，所以不必做去重或节流
    QObject::connect(main_window_, &MainWindow::FocusLost,
                     this, &AppCore::RecordCursorPosition);

    // Alt+Z 直接隐藏窗口时不一定走得到失焦事件，这里再兜一次。
    // 隐藏前已经保存过文档，而且隐藏期间不能再改内容，此刻读到的就是最终位置
    QObject::connect(main_window_, &MainWindow::WindowHidden,
                     this, &AppCore::RecordCursorPosition);

    QObject::connect(editor_view_, &EditorView::SaveRequested,
                     this, [this]()
                     {
        // 手动保存失败时每次都提示（自动保存只提示一次）
        if (SaveCurrentDocument()) return;
        save_failure_notified_ = true;
        QMessageBox::warning(main_window_, "KBQuick",
                             QString::fromUtf8("保存失败，修改尚未写入磁盘。\n\n%1").arg(last_save_error_)); });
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
            if (!SaveBeforeSwitch()) return;
            if (OpenDocument(path))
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
                    // updated_at 缺失或为负数时 localtime 返回空指针，strftime 会直接崩溃；
                    // 改用 QDateTime，并且只显示有效的时间
                    DocumentMeta meta = MetaJson::Load(path / "meta.json");
                    if (meta.updated_at > 0) {
                        saveTime = QDateTime::fromSecsSinceEpoch(meta.updated_at)
                                       .toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
                    }
                } catch (...) {}
                docPath = QString::fromStdWString(path.wstring());
            }
        }
        main_window_->EnterStatusIndicator(saved, saveTime, docPath, pending_image_saves_); });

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
                     qApp, [this]()
                     { OnExitRequested(); });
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
    // 托盘"暂停监控"默认未勾选；配置里关闭了监控时要同步为勾选，否则需要点两次才能恢复
    if (tray_manager_)
        tray_manager_->SetClipboardPausedChecked(!config_manager_->IsClipboardMonitorEnabled());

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
