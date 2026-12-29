#pragma once

#include "JSON.h"

#include <wx/event.h>
#include <wx/string.h>

enum PropertyeType {
    PT_BOOL,
    PT_CHOICE,
    PT_COLOR_PICKER,
    PT_FILE_PICKER,
    PT_FONT_PICKER,
    PT_MULTI_STRING_PICKER,
    PT_STRING,
    PT_VIRTUAL_FOLDER_PICKER,
    PT_COMBOX,
    PT_CATEGORY,
    PT_INT,
    PT_COL_HEADER_FLAGS,
    PT_BITMAP,
    PT_BITMAPTEXT_TABLE,
};

wxString PropertyTypeToString(PropertyeType type);

const extern wxEventType wxEVT_WXC_PROPERTY_CHANGED;
class PropertyBase : public wxEvtHandler
{
protected:
    wxString m_label; // untranslated label of the property, for use in the properties sheet
    wxString m_tooltip; // untranslated tooltip of the property, for use in the properties sheet

    void DoBaseSerialize(JSONItem& json) const;
    void DoBaseUnSerialize(const JSONItem& json);
    void NotifyChanged();

public:
    explicit PropertyBase(const wxString& tooltip);
    ~PropertyBase() override = default;

    void SetLabel(const wxString& label) { this->m_label = label; }

    const wxString& GetLabel() const { return m_label; }

    wxString GetLabelForUI() const
    {
        wxString label = wxGetTranslation(GetLabel());
        label.EndsWith(":", &label);
        return label;
    }

    void SetTooltip(const wxString& tooltip) { this->m_tooltip = tooltip; }
    const wxString& GetTooltip() const { return wxGetTranslation(m_tooltip); }

    virtual wxArrayString GetOptions() const { return wxArrayString(); }

    virtual wxArrayInt GetOptionsValues() const { return wxArrayInt(); }

    virtual PropertyeType GetType() = 0;
    virtual void SetValue(const wxString& value) = 0;
    virtual wxString GetValue() const = 0;
    virtual long GetValueLong() const { return 0; }
    virtual JSONItem Serialize() const = 0;
    virtual void UnSerialize(const JSONItem& json) = 0;
};
