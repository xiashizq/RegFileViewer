#pragma once

#include "core/fileparser.h"

#include <QDialog>

class QCheckBox;
class QComboBox;
class QLineEdit;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;

namespace rfv {

/// 未被 ini 配置识别的文本文件（内部清算、产品导出、.data 等）
/// 打开时的解析设置窗口：选择分隔符（预设 + 自定义）、指定表头行号、
/// 数据起始行号，或勾选无表头（列名自动为“字段1、字段2…”）。
class DelimiterDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Mode
    {
        Delimiter,    ///< 按设置的表头/数据行解析
        Definitions,  ///< 转入“全部配置方案”选择流程
    };

    explicit DelimiterDialog(const FileProbe& probe, QWidget* parent = nullptr);

    /// 用户选择的分隔符（单个字符，制表符为 "\t"）
    QString delimiter() const;

    /// 表头行号（1 开始）；勾选“文件没有表头”时返回 0
    int headerRow() const;

    /// 数据起始行号（1 开始）
    int dataBeginRow() const;

    Mode mode() const;

private:
    void updatePreview();
    void presetChanged(int index);

    FileProbe m_probe;
    QComboBox* m_presetCombo = nullptr;
    QLineEdit* m_customEdit = nullptr;
    QCheckBox* m_noHeaderCheck = nullptr;
    QSpinBox* m_headerSpin = nullptr;
    QSpinBox* m_dataSpin = nullptr;
    QLabel* m_errorLabel = nullptr;
    QPlainTextEdit* m_preview = nullptr;
    QLabel* m_hintLabel = nullptr;
    QPushButton* m_okButton = nullptr;
    Mode m_mode = Mode::Delimiter;
};

} // namespace rfv
