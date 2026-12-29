#pragma once

#include "property_base.h" // Base class: PropertyBase

class MultiStringsProperty : public PropertyBase
{
protected:
    wxString m_value;

public:
    MultiStringsProperty(const wxString& label,
                         const wxString& tooltip);
    ~MultiStringsProperty() override = default;

public:
    wxString GetValue() const override;
    JSONItem Serialize() const override;
    void SetValue(const wxString& value) override;
    void UnSerialize(const JSONItem& json) override;
    PropertyeType GetType() override { return PT_MULTI_STRING_PICKER; }
};
