#include "gui/delimiterdialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileInfo>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

namespace {

/// 根据文件前几行猜一个最可能的初始分隔符：
/// 统计各候选在前 12 行里的出现次数，取最多的（平局按候选顺序）。
QString guessDelimiter(const rfv::FileProbe& probe)
{
    const QStringList candidates{
        QStringLiteral("|"), QStringLiteral(","), QStringLiteral(";"),
        QStringLiteral("\t"), QStringLiteral("^"), QStringLiteral("~"),
    };

    QString best;
    int bestCount = 0;
    const int scanCount = qMin(probe.previewLines.size(), 12);
    for (const QString& candidate : candidates) {
        int count = 0;
        for (int i = 0; i < scanCount; ++i)
            count += probe.previewLines.at(i).count(candidate);
        if (count > bestCount) {
            bestCount = count;
            best = candidate;
        }
    }
    return best;
}

} // namespace

namespace rfv {

DelimiterDialog::DelimiterDialog(const FileProbe& probe, QWidget* parent)
    : QDialog(parent)
    , m_probe(probe)
{
    setWindowTitle(QStringLiteral("选择分隔符与表头"));
    resize(640, 540);

    auto* layout = new QVBoxLayout(this);

    QString sizeText;
    if (m_probe.fileSize >= 1024 * 1024)
        sizeText = QStringLiteral("%1 MB").arg(m_probe.fileSize / 1024.0 / 1024.0, 0, 'f', 1);
    else
        sizeText = QStringLiteral("%1 KB").arg(qMax<qint64>(1, m_probe.fileSize / 1024));

    QString intro;
    if (m_probe.isDelimited) {
        intro = QStringLiteral(
                    "文件：%1    大小：%2    编码：%3\n"
                    "已识别为内部清算文件（竖线“|”分隔，表头第 %4 行，数据从第 %5 行开始）。\n"
                    "可直接确认，也可修改分隔符、表头行或数据起始行：")
                .arg(m_probe.fileName, sizeText,
                     m_probe.encoding.isEmpty() ? QStringLiteral("-") : m_probe.encoding)
                .arg(m_probe.delimitedDataBeginRow > 0 ? m_probe.delimitedDataBeginRow - 1 : 1)
                .arg(m_probe.delimitedDataBeginRow > 0 ? m_probe.delimitedDataBeginRow : 2);
    } else {
        intro = QStringLiteral(
                    "该文件未能通过解析配置自动识别。\n"
                    "文件：%1    大小：%2    编码：%3\n"
                    "请选择分隔符、表头行和数据起始行，数据区每一行都会读取：")
                .arg(m_probe.fileName, sizeText,
                     m_probe.encoding.isEmpty() ? QStringLiteral("-") : m_probe.encoding);
    }
    auto* introLabel = new QLabel(intro, this);
    introLabel->setWordWrap(true);
    layout->addWidget(introLabel);

    // 分隔符（预设 + 自定义）
    auto* presetRow = new QHBoxLayout();
    presetRow->addWidget(new QLabel(QStringLiteral("预设分隔符："), this));
    m_presetCombo = new QComboBox(this);
    m_presetCombo->setObjectName(QStringLiteral("delimiterPreset"));
    m_presetCombo->addItem(QStringLiteral("竖线 |"), QStringLiteral("|"));
    m_presetCombo->addItem(QStringLiteral("逗号 ,"), QStringLiteral(","));
    m_presetCombo->addItem(QStringLiteral("分号 ;"), QStringLiteral(";"));
    m_presetCombo->addItem(QStringLiteral("制表符 Tab"), QStringLiteral("\t"));
    m_presetCombo->addItem(QStringLiteral("空格"), QStringLiteral(" "));
    m_presetCombo->addItem(QStringLiteral("插入符 ^"), QStringLiteral("^"));
    m_presetCombo->addItem(QStringLiteral("波浪号 ~"), QStringLiteral("~"));
    presetRow->addWidget(m_presetCombo);
    presetRow->addSpacing(16);
    presetRow->addWidget(new QLabel(QStringLiteral("自定义（单个字符）："), this));
    m_customEdit = new QLineEdit(this);
    m_customEdit->setObjectName(QStringLiteral("delimiterEdit"));
    m_customEdit->setMaxLength(1);
    m_customEdit->setMaximumWidth(90);
    m_customEdit->setClearButtonEnabled(true);
    presetRow->addWidget(m_customEdit);
    presetRow->addStretch(1);
    layout->addLayout(presetRow);

    m_errorLabel = new QLabel(this);
    m_errorLabel->setStyleSheet(QStringLiteral("color: #c00000;"));
    m_errorLabel->hide();
    layout->addWidget(m_errorLabel);

    // 预设表头选项：勾选后不读取表头行，列名自动为“字段N”
    m_noHeaderCheck = new QCheckBox(QStringLiteral(
        "使用预设表头（不读取表头行，列名自动为“字段1、字段2…”）"), this);
    m_noHeaderCheck->setObjectName(QStringLiteral("noHeaderCheck"));
    layout->addWidget(m_noHeaderCheck);

    // 表头行 / 数据起始行（均可直接键入）
    auto* rowSpin = new QHBoxLayout();
    rowSpin->addWidget(new QLabel(QStringLiteral("表头行：第"), this));
    m_headerSpin = new QSpinBox(this);
    m_headerSpin->setObjectName(QStringLiteral("headerSpin"));
    m_headerSpin->setRange(1, 999999);
    m_headerSpin->setAccelerated(true);
    m_headerSpin->setMaximumWidth(110);
    rowSpin->addWidget(m_headerSpin);
    rowSpin->addWidget(new QLabel(QStringLiteral("行    数据行从第"), this));
    m_dataSpin = new QSpinBox(this);
    m_dataSpin->setObjectName(QStringLiteral("dataSpin"));
    m_dataSpin->setRange(1, 999999);
    m_dataSpin->setAccelerated(true);
    m_dataSpin->setMaximumWidth(110);
    rowSpin->addWidget(m_dataSpin);
    rowSpin->addWidget(new QLabel(QStringLiteral("行开始"), this));
    rowSpin->addStretch(1);
    layout->addLayout(rowSpin);

    connect(m_presetCombo, qOverload<int>(&QComboBox::currentIndexChanged),
            this, &DelimiterDialog::presetChanged);
    connect(m_customEdit, &QLineEdit::textChanged,
            this, [this](const QString&) { updatePreview(); });
    connect(m_noHeaderCheck, &QCheckBox::toggled, this, [this](bool checked) {
        // 勾选预设表头后，表头行参数不参与解析，输入框置灰
        m_headerSpin->setEnabled(!checked);
        m_dataSpin->setMinimum(checked ? 1 : m_headerSpin->value() + 1);
        updatePreview();
    });
    connect(m_headerSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this](int value) {
        // 有表头时数据行不能早于表头行
        m_dataSpin->setMinimum(value + 1);
        updatePreview();
    });
    connect(m_dataSpin, qOverload<int>(&QSpinBox::valueChanged),
            this, [this](int) { updatePreview(); });

    // 切分预览
    layout->addWidget(new QLabel(QStringLiteral("切分预览（按当前分隔符）："), this));
    m_preview = new QPlainTextEdit(this);
    m_preview->setReadOnly(true);
    m_preview->setFont(QFont(QStringLiteral("Consolas"), 9));
    layout->addWidget(m_preview, 1);

    m_hintLabel = new QLabel(this);
    m_hintLabel->setWordWrap(true);
    layout->addWidget(m_hintLabel);

    // 底部按钮：解析 / 选择配置方案 / 取消
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok
                                             | QDialogButtonBox::Cancel,
                                         this);
    m_okButton = buttons->button(QDialogButtonBox::Ok);
    m_okButton->setText(QStringLiteral("按此设置解析"));
    m_okButton->setEnabled(false);
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));

    auto* definitionsButton = new QPushButton(QStringLiteral("选择配置方案…"), this);
    definitionsButton->setToolTip(QStringLiteral(
        "该文件也可能是定长文件但缺少配置，转而手动选择解析方案"));
    buttons->addButton(definitionsButton, QDialogButtonBox::ActionRole);
    connect(definitionsButton, &QPushButton::clicked, this, [this]() {
        m_mode = Mode::Definitions;
        accept();
    });

    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);

    // 初始分隔符：自动识别为竖线分隔的文件强制预填“|”；
    // 其余优先用上次的选择，否则按文件内容猜测
    QString initial = m_probe.isDelimited
            ? QStringLiteral("|")
            : QSettings().value(QStringLiteral("lastDelimiter")).toString();
    if (initial.isEmpty())
        initial = guessDelimiter(probe);

    int presetIndex = m_presetCombo->findData(initial);
    if (presetIndex < 0)
        presetIndex = m_presetCombo->findData(QStringLiteral("|"));
    m_presetCombo->blockSignals(true);
    m_presetCombo->setCurrentIndex(presetIndex);
    m_presetCombo->blockSignals(false);
    m_customEdit->setText(initial);

    // 初始行号：自动识别的文件用识别结果，否则表头第 1 行、数据第 2 行
    const int detectedHeader = m_probe.delimitedDataBeginRow > 0
            ? m_probe.delimitedDataBeginRow - 1 : 1;
    const int detectedData = m_probe.delimitedDataBeginRow > 0
            ? m_probe.delimitedDataBeginRow : 2;
    m_dataSpin->setMinimum(detectedHeader + 1);
    m_headerSpin->setValue(detectedHeader);
    m_dataSpin->setValue(detectedData);

    updatePreview();
}

void DelimiterDialog::presetChanged(int index)
{
    const QString preset = m_presetCombo->itemData(index).toString();
    if (!preset.isEmpty()) {
        m_customEdit->setText(preset);
    } else {
        m_customEdit->setFocus();
        m_customEdit->selectAll();
    }
}

void DelimiterDialog::updatePreview()
{
    const QString text = m_customEdit->text();
    m_okButton->setEnabled(false);

    if (text.isEmpty()) {
        m_errorLabel->setText(QStringLiteral("请输入或选择一个分隔符。"));
        m_errorLabel->show();
        m_preview->setPlainText(QStringLiteral("（未选择分隔符）"));
        return;
    }

    const QChar delim = text.at(0);
    const QString display = delim == QLatin1Char('\t') ? QStringLiteral("Tab")
                                                       : QString(delim);
    const bool noHeader = m_noHeaderCheck->isChecked();
    const int headerRow = m_headerSpin->value();
    const int dataBeginRow = m_dataSpin->value();
    m_errorLabel->hide();

    m_hintLabel->setText(noHeader
        ? QStringLiteral("提示：预设表头——数据区从第 %1 行起的每个非空行都会读取为"
                         "数据行，列名自动为“字段1、字段2…”；保存时用同样的分隔符写回。")
                .arg(dataBeginRow)
        : QStringLiteral("提示：表头取第 %1 行，数据区从第 %2 行起的每个非空行"
                         "都会读取为数据行；保存时用同样的分隔符写回。")
                .arg(headerRow).arg(dataBeginRow));

    QString preview;
    preview += noHeader
            ? QStringLiteral("【预设表头：数据区每行都是数据行，列名自动为“字段1、字段2…”】\n\n")
            : QStringLiteral("【表头=第 %1 行，数据从第 %2 行开始】\n\n")
                    .arg(headerRow).arg(dataBeginRow);

    const int previewCount = qMin(m_probe.previewLines.size(), 10);
    for (int i = 1; i <= previewCount; ++i) {
        const QString line = m_probe.previewLines.at(i - 1);
        if (line.trimmed().isEmpty())
            continue;

        QString role;
        if (noHeader) {
            role = i < dataBeginRow ? QStringLiteral("元数据") : QStringLiteral("数据");
        } else {
            if (i < headerRow)
                role = QStringLiteral("元数据");
            else if (i == headerRow)
                role = QStringLiteral("表头");
            else if (i < dataBeginRow)
                role = QStringLiteral("跳过");
            else
                role = QStringLiteral("数据");
        }

        const QStringList fields = line.split(delim);
        preview += QStringLiteral("第 %1 行（%2）：%3 列\n")
                .arg(i).arg(role).arg(fields.size());
        const int showFields = qMin(fields.size(), 6);
        for (int f = 0; f < showFields; ++f) {
            QString field = fields.at(f).trimmed();
            if (field.size() > 24)
                field = field.left(24) + QStringLiteral("…");
            preview += QStringLiteral("    [%1]\n").arg(field);
        }
        if (fields.size() > showFields)
            preview += QStringLiteral("    … 共 %1 列\n").arg(fields.size());
    }
    if (previewCount == 0)
        preview += QStringLiteral("（文件前几行为空）");
    m_preview->setPlainText(preview);
    m_preview->verticalScrollBar()->setValue(0);

    m_okButton->setEnabled(true);
}

QString DelimiterDialog::delimiter() const
{
    return m_customEdit->text();
}

int DelimiterDialog::headerRow() const
{
    // 勾选预设表头时返回 0（不读取表头行）
    return m_noHeaderCheck->isChecked() ? 0 : m_headerSpin->value();
}

int DelimiterDialog::dataBeginRow() const
{
    return m_dataSpin->value();
}

DelimiterDialog::Mode DelimiterDialog::mode() const
{
    return m_mode;
}

} // namespace rfv
