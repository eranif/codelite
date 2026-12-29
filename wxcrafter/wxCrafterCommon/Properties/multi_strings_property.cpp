#include "multi_strings_property.h"

MultiStringsProperty::MultiStringsProperty(const wxString& label,
                                           const wxString& tooltip)
    : PropertyBase(tooltip)
{
    SetLabel(label);
}

wxString MultiStringsProperty::GetValue() const { return m_value; }

JSONItem MultiStringsProperty::Serialize() const
{
    JSONItem element = JSONItem::createObject();
    element.addProperty(wxT("type"), wxT("multi-string"));
    DoBaseSerialize(element);
    element.addProperty(wxT("m_value"), m_value);
    return element;
}

void MultiStringsProperty::SetValue(const wxString& value) { m_value = value; }

void MultiStringsProperty::UnSerialize(const JSONItem& json)
{
    DoBaseUnSerialize(json);
    m_value = json.namedObject(wxT("m_value")).toString();
}
