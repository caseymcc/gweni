#ifndef _gweni_dataTableVirtual_example_h_
#define _gweni_dataTableVirtual_example_h_

#include <gweni/controls/base.h>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace gweni
{
namespace controls
{
class CheckBoxWithLabel;
class DataTable;
class DataTableRow;
class Label;
}

class DataTableVirtualDemo: public controls::Base
{
public:
    GWENI_CONTROL(DataTableVirtualDemo, controls::Base);

public:
    //! The records, as many as the table is given.
    static constexpr size_t RecordCount=100000;

    //! Shows the first `count` records (at most RecordCount), in the current
    //! sort order; the selected record stays selected if it is among them.
    void setRecordCount(size_t count);
    size_t getRecordCount() const { return m_order.size(); }
    //! The record the table's item shows.
    uint32_t recordAt(size_t item) const { return m_order[item]; }

    //! A header was clicked: the records are put in that column's order.
    void onSortChanged(event::Info info);
    void onSelectionChange(event::Info info);

    //! Multiple selection (off by default), keyed by record: a click, Ctrl,
    //! Shift, the keys and Ctrl+A, the set kept across a sort. Its check box
    //! sets it too.
    void setMultiSelect(bool multi);
    bool isMultiSelect() const { return m_multi; }
    //! Whether the label follows the selection (on by default): a scenario
    //! turns it off to count a selection's own work.
    void setShowSelection(bool show) { m_showSelection=show; }
    //! The item showing a record, or DataTable::NoItem.
    size_t itemOf(uint32_t record) const;
    //! A record's Name and Score as shown: an edited one's committed value.
    std::string recordName(uint32_t record) const;
    std::string recordScore(uint32_t record) const;
    //! Whether the edit label follows the edits (on by default).
    void setShowEdits(bool show) { m_showEdits=show; }
    //! The rows the binder has filled so far.
    size_t bindCount() const { return m_binds; }

    controls::DataTable *m_table=nullptr;
    controls::Label *m_sorted=nullptr;
    controls::Label *m_selected=nullptr;
    controls::CheckBoxWithLabel *m_multiBox=nullptr;
    controls::Label *m_edited=nullptr;

private:
    void onCellEdit(event::Info info);
    void onColumnMoved(event::Info info);
    void bind(controls::DataTableRow *row, size_t item);
    //! Puts m_order in the table's sort order and the selection on its record.
    void sortRecords();
    void onMultiChanged(event::Info info);

    //! The record each item shows: item i is record m_order[i].
    std::vector<uint32_t> m_order;
    //! The item each record shows in: m_itemOf[m_order[i]] == i.
    std::vector<uint32_t> m_itemOf;
    //! The Names and Scores (hundredths) edited, by record.
    std::unordered_map<uint32_t, std::string> m_names;
    std::unordered_map<uint32_t, uint32_t> m_scores;
    bool m_multi=false;
    bool m_showEdits=true;
    size_t m_binds=0;
    bool m_showSelection=true;
    //! The selected record, or -1.
    int64_t m_selectedRecord=-1;
};

}//namespace gweni

#endif//_gweni_dataTableVirtual_example_h_
