// 临时验证工具：真实驱动 MainWindow::openFile，验证“未被 ini 配置识别的文件
// 一律弹出分隔符选择窗”（含自动识别为竖线的内部清算文件）。
// 用法：rfv_dialogtest.exe <文件路径> <期望预填分隔符，如 , 或 |>
// 输出截图到 %TEMP%\rfv_dialog.png 供人工检查。
#include "core/configrepository.h"
#include "core/fileparser.h"
#include "gui/delimiterdialog.h"
#include "gui/filterpopup.h"
#include "gui/mainwindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>
#include <cstdio>

#define RFV_PRINT(...) do { printf(__VA_ARGS__); fflush(stdout); } while (0)

namespace {

int g_checked = 0;
int g_failures = 0;

void check(bool ok, const char* what)
{
    RFV_PRINT("[%s] %s\n", ok ? "OK" : "FAIL", what);
    ++g_checked;
    if (!ok)
        ++g_failures;
}

} // namespace

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("rfv-dialogtest"));
    QApplication::setOrganizationName(QStringLiteral("rfv-dialogtest"));
    // 清掉测试自身的历史设置（如上次记住的分隔符），保证用例可重复
    QSettings().clear();

    const QString path = argc > 1 ? QString::fromLocal8Bit(argv[1])
                                  : QDir::tempPath() + QStringLiteral("/rfv_dialogtest.csv");
    const QString expectedDelimiter = argc > 2 ? QString::fromLocal8Bit(argv[2])
                                               : QStringLiteral(",");

    rfv::ConfigRepository repository;

    // 诊断：探测与候选匹配情况
    rfv::FileProbe probe;
    QString probeError;
    const bool probed = rfv::FileParser::probe(path, probe, &probeError);
    RFV_PRINT("文件：%s\n", qUtf8Printable(path));
    RFV_PRINT("probe ok=%d isOfd=%d isDelimited=%d firstLine=%s\n",
              probed, probe.isOfd, probe.isDelimited,
              qUtf8Printable(probe.firstLine));
    RFV_PRINT("candidates=%d\n",
              int(repository.candidates(probe.isOfd, probe.version, probe.fileType,
                                        probe.fileName, probe.firstLine).size()));

    rfv::MainWindow window(&repository);
    window.show();
    window.resize(1000, 600);

    // FilterPopup：文本筛选输入框实时过滤清单
    {
        rfv::FilterPopup popup;
        popup.setup(QStringList{ QStringLiteral("苹果"), QStringLiteral("香蕉"),
                                 QStringLiteral("梨") },
                    QSet<QString>(), QString());
        auto* edit = popup.findChild<QLineEdit*>();
        auto* list = popup.findChild<QListWidget*>();
        check(edit != nullptr && list != nullptr, "筛选弹窗包含文本框与清单");
        if (edit && list) {
            edit->setText(QStringLiteral("果"));
            int visible = 0;
            for (int i = 1; i < list->count(); ++i)
                if (!list->item(i)->isHidden())
                    ++visible;
            check(visible == 1, "输入“果”后清单实时过滤只剩 1 项");

            edit->setText(QStringLiteral("zzz"));
            visible = 0;
            for (int i = 1; i < list->count(); ++i)
                if (!list->item(i)->isHidden())
                    ++visible;
            check(visible == 0, "输入无匹配文本后清单为空");

            edit->setText(QString());
            visible = 0;
            for (int i = 1; i < list->count(); ++i)
                if (!list->item(i)->isHidden())
                    ++visible;
            check(visible == 3, "清空文本后清单恢复全部 3 项");
        }
    }

    // 看门狗：任何情况下 10 秒后强制退出
    QTimer::singleShot(10000, [&app]() { RFV_PRINT("[看门狗] 强制退出\n"); app.quit(); });

    // 打开文件（未识别 → 应弹 DelimiterDialog）
    QTimer::singleShot(200, [&window, &path]() { window.openFile(path); });

    // 800ms 后检查模态窗口
    QTimer::singleShot(1000, [&window, &expectedDelimiter]() {
        QWidget* modal = QApplication::activeModalWidget();
        auto* dialog = qobject_cast<rfv::DelimiterDialog*>(modal);
        check(dialog != nullptr, "未识别文件打开时弹出 DelimiterDialog");

        if (dialog) {
            const QString shot = QDir::tempPath() + QStringLiteral("/rfv_dialog.png");
            dialog->grab().save(shot);
            RFV_PRINT("       截图：%s\n", qUtf8Printable(shot));

            auto* edit = dialog->findChild<QLineEdit*>(QStringLiteral("delimiterEdit"));
            check(edit != nullptr, "弹窗包含分隔符输入框");
            if (edit) {
                RFV_PRINT("       预填分隔符=[%s]  期望=[%s]\n",
                          qUtf8Printable(edit->text()),
                          qUtf8Printable(expectedDelimiter));
                check(edit->text() == expectedDelimiter, "预填分隔符符合预期");
            }

            auto* headerSpin = dialog->findChild<QSpinBox*>(QStringLiteral("headerSpin"));
            auto* dataSpin = dialog->findChild<QSpinBox*>(QStringLiteral("dataSpin"));
            check(headerSpin != nullptr && dataSpin != nullptr,
                  "弹窗包含表头行 / 数据起始行选择框");
            if (headerSpin && dataSpin) {
                RFV_PRINT("       表头行=%d 数据起始行=%d\n",
                          dialog->headerRow(), dialog->dataBeginRow());
            }

            auto* buttonBox = dialog->findChild<QDialogButtonBox*>();
            check(buttonBox != nullptr, "弹窗包含按钮区");
            if (buttonBox) {
                QPushButton* ok = buttonBox->button(QDialogButtonBox::Ok);
                check(ok != nullptr && ok->isEnabled(), "“按此分隔符解析”按钮可用");
                if (ok && ok->isEnabled())
                    ok->click();
            }
        } else if (modal) {
            RFV_PRINT("       弹出了其他窗口：%s\n", qUtf8Printable(modal->objectName()));
        } else {
            RFV_PRINT("       没有任何模态窗口弹出！\n");
        }
    });

    // 2 秒后检查文档是否加载
    QTimer::singleShot(2200, [&]() {
        check(window.hasDocument(), "点击解析后文档已加载到主窗口");
        if (!window.hasDocument()) {
            if (QWidget* modal = QApplication::activeModalWidget())
                modal->close();
        }
        QTimer::singleShot(200, [&app, &window]() {
            window.close();
            app.quit();
        });
    });

    app.exec();

    RFV_PRINT("==== 检查项 %d 个，失败 %d ====\n", g_checked, g_failures);
    return g_failures == 0 ? 0 : 1;
}
