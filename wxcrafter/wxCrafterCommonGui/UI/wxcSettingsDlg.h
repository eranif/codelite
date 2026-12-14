#pragma once
#include "gui.hpp"

wxDECLARE_EVENT(wxEVT_WXC_LANGUAGE_CHANGED, wxCommandEvent);

class wxcSettingsDlg : public wxcSettingsDlgBase
{
public:
    wxcSettingsDlg(wxWindow* parent, bool standAlone);
    ~wxcSettingsDlg() override = default;
    bool IsRestartRequired() const;

protected:
    void OnOk(wxCommandEvent& event) override;

private:
    bool m_useTabModeStart = false;
    wxString m_languageStart;
    bool m_standAlone;
};
