#include "gui/rowdetaildialog.h"

#include "core/tablemodel.h"

#include <QColor>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTableWidget>
#include <QVBoxLayout>

namespace rfv {

namespace {

/// 列表的各列索引
enum DetailColumn
{
    ColumnSerial = 0,   // 序号
    ColumnNameEn,       // 英文名
    ColumnNameCn,       // 中文名
    ColumnValue,        // 字段值
    ColumnDictionary,   // 字典解释
    ColumnCount
};

} // namespace

RowDetailDialog::RowDetailDialog(const TableModel* model, int documentRow,
                                 int serialNumber, QWidget* parent)
    : QDialog(parent)
    , m_model(model)
    , m_documentRow(documentRow)
{
    const int dataColumns = model ? model->dataColumnCount() : 0;
    m_totalRows = dataColumns;

    setWindowTitle(QStringLiteral("行详情 - 列表序号 %1（共 %2 项）")
                       .arg(serialNumber).arg(dataColumns));
    setWindowFlag(Qt::WindowContextHelpButtonHint, false);
    resize(880, 560);

    auto* layout = new QVBoxLayout(this);

    // ---- 顶部搜索栏：搜索框 + 搜索按钮 --------------------------------
    auto* searchBar = new QHBoxLayout();
    m_searchEdit = new QLineEdit(this);
    m_searchEdit->setPlaceholderText(
                QStringLiteral("搜索英文名 / 中文名 / 字段值 / 字典解释"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchButton = new QPushButton(QStringLiteral("搜索"), this);
    m_searchButton->setDefault(true);
    searchBar->addWidget(m_searchEdit, 1);
    searchBar->addWidget(m_searchButton);
    layout->addLayout(searchBar);

    // ---- 字段明细表 ---------------------------------------------------
    m_table = new QTableWidget(this);
    m_table->setColumnCount(ColumnCount);
    m_table->setHorizontalHeaderLabels(QStringList()
        << QStringLiteral("序号")
        << QStringLiteral("英文名")
        << QStringLiteral("中文名")
        << QStringLiteral("字段值")
        << QStringLiteral("字典解释"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setWordWrap(false);
    m_table->verticalHeader()->setVisible(false);

    QHeaderView* header = m_table->horizontalHeader();
    header->setHighlightSections(false);
    header->setSectionResizeMode(ColumnSerial, QHeaderView::ResizeToContents);
    header->setSectionResizeMode(ColumnNameEn, QHeaderView::Interactive);
    header->setSectionResizeMode(ColumnNameCn, QHeaderView::Interactive);
    header->setSectionResizeMode(ColumnValue, QHeaderView::Stretch);
    header->setSectionResizeMode(ColumnDictionary, QHeaderView::Stretch);
    m_table->setColumnWidth(ColumnNameEn, 190);
    m_table->setColumnWidth(ColumnNameCn, 190);

    const Document* doc = model ? model->document() : nullptr;
    for (int dataColumn = 0; dataColumn < dataColumns; ++dataColumn) {
        const bool extra = model->isExtraColumn(dataColumn);

        QString nameEn = QStringLiteral("-");
        QString nameCn = model->dataColumnHeader(dataColumn);
        if (!extra && doc && dataColumn < doc->definition.fields.size()) {
            const FieldDefinition& field = doc->definition.fields.at(dataColumn);
            nameEn = field.nameEn;
            nameCn = field.nameCn;
        }

        const QString value = model->cellValue(documentRow, dataColumn);
        const QString meaning = extra
                ? QString() : model->translatedValue(documentRow, dataColumn);

        const int row = m_table->rowCount();
        m_table->insertRow(row);

        auto* serial = new QTableWidgetItem(QString::number(row + 1));
        serial->setTextAlignment(Qt::AlignHCenter | Qt::AlignVCenter);
        serial->setForeground(QColor(120, 120, 120));
        m_table->setItem(row, ColumnSerial, serial);

        auto* en = new QTableWidgetItem(nameEn);
        en->setToolTip(nameEn);
        m_table->setItem(row, ColumnNameEn, en);

        auto* cn = new QTableWidgetItem(nameCn);
        cn->setToolTip(nameCn);
        m_table->setItem(row, ColumnNameCn, cn);

        auto* valueItem = new QTableWidgetItem(value);
        valueItem->setToolTip(value);
        if (extra)
            valueItem->setForeground(QColor(90, 110, 170));
        m_table->setItem(row, ColumnValue, valueItem);

        const QString dictText = meaning.isEmpty()
                ? QStringLiteral("-") : meaning;
        auto* dictItem = new QTableWidgetItem(dictText);
        dictItem->setToolTip(dictText);
        if (meaning.isEmpty())
            dictItem->setForeground(QColor(150, 150, 150));
        m_table->setItem(row, ColumnDictionary, dictItem);

        // 新增列没有接口字段信息，在英文名处给出提示
        if (extra) {
            en->setText(QStringLiteral("（新增列）"));
            en->setToolTip(QStringLiteral("用户新增列，仅用于导出 CSV/JSON，"
                                          "不会写入接口文件"));
        }
    }

    layout->addWidget(m_table, 1);

    // ---- 底部：匹配统计 + 关闭按钮 ------------------------------------
    auto* bottomBar = new QHBoxLayout();
    m_matchLabel = new QLabel(this);
    bottomBar->addWidget(m_matchLabel);
    bottomBar->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    buttons->button(QDialogButtonBox::Close)->setText(QStringLiteral("关闭"));
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    bottomBar->addWidget(buttons);
    layout->addLayout(bottomBar);

    // 输入变化实时过滤；搜索按钮 / 回车过滤并定位第一个匹配行
    connect(m_searchEdit, &QLineEdit::textChanged, this, [this]() { applyFilter(); });
    connect(m_searchEdit, &QLineEdit::returnPressed, this, [this]() { applySearch(true); });
    connect(m_searchButton, &QPushButton::clicked, this, [this]() { applySearch(true); });

    applySearch(false);
}

void RowDetailDialog::applyFilter()
{
    applySearch(false);
}

void RowDetailDialog::searchClicked()
{
    applySearch(true);
}

void RowDetailDialog::applySearch(bool selectFirstMatch)
{
    if (!m_table)
        return;

    const QString text = m_searchEdit->text().trimmed();
    int matched = 0;
    int firstMatchedRow = -1;

    for (int row = 0; row < m_table->rowCount(); ++row) {
        bool match = text.isEmpty();
        if (!match) {
            for (int column = ColumnNameEn; column < ColumnCount; ++column) {
                const QTableWidgetItem* item = m_table->item(row, column);
                if (item && item->text().contains(text, Qt::CaseInsensitive)) {
                    match = true;
                    break;
                }
            }
        }
        m_table->setRowHidden(row, !match);
        if (match) {
            ++matched;
            if (firstMatchedRow < 0)
                firstMatchedRow = row;
        }
    }

    if (text.isEmpty()) {
        m_matchLabel->setText(QStringLiteral("共 %1 项").arg(m_totalRows));
    } else {
        m_matchLabel->setText(QStringLiteral("匹配 %1 / %2 项")
                                  .arg(matched).arg(m_totalRows));
    }

    if (selectFirstMatch && firstMatchedRow >= 0) {
        m_table->clearSelection();
        m_table->selectRow(firstMatchedRow);
        m_table->scrollTo(m_table->model()->index(firstMatchedRow, ColumnSerial),
                          QAbstractItemView::PositionAtTop);
    }
}

} // namespace rfv
