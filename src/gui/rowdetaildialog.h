#pragma once

#include <QDialog>

class QLineEdit;
class QLabel;
class QPushButton;
class QTableWidget;

namespace rfv {

class TableModel;

/// 行详情弹窗：把表格一行的每个字段展开成弹窗列表，
/// 列为 序号 / 英文名 / 中文名 / 字段值 / 字典解释。
/// 顶部提供搜索框 + 搜索按钮，可按关键字过滤弹窗列表中的行。
class RowDetailDialog : public QDialog
{
    Q_OBJECT

public:
    /// documentRow 为 Document 行索引；serialNumber 为表格左侧显示的列表序号（1 开始）
    RowDetailDialog(const TableModel* model, int documentRow, int serialNumber,
                    QWidget* parent = nullptr);

private slots:
    /// 输入变化时实时过滤；搜索按钮 / 回车执行过滤并选中第一个匹配行
    void applyFilter();
    void searchClicked();

private:
    void applySearch(bool selectFirstMatch);

    const TableModel* m_model = nullptr;
    int m_documentRow = -1;
    int m_totalRows = 0;

    QLineEdit* m_searchEdit = nullptr;
    QPushButton* m_searchButton = nullptr;
    QLabel* m_matchLabel = nullptr;
    QTableWidget* m_table = nullptr;
};

} // namespace rfv
