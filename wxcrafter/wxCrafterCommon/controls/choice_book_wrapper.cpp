#include "choice_book_wrapper.h"

ChoiceBookWrapper::ChoiceBookWrapper()
    : NotebookBaseWrapper(ID_WXCHOICEBOOK)
{
    RegisterEvent(
        wxT("wxEVT_COMMAND_CHOICEBOOK_PAGE_CHANGED"), wxT("wxChoicebookEvent"), wxTRANSLATE("The page selection was changed"));
    RegisterEvent(wxT("wxEVT_COMMAND_CHOICEBOOK_PAGE_CHANGING"),
                  wxT("wxChoicebookEvent"),
                  wxTRANSLATE("The page selection is about to be changed. This event can be vetoed"));

    SetPropertyString(wxTRANSLATE("Common Settings"), "wxChoicebook");
    m_namePattern = wxT("m_choicebook");
    SetName(GenerateName());
}

wxcWidget* ChoiceBookWrapper::Clone() const { return new ChoiceBookWrapper(); }

void ChoiceBookWrapper::GetIncludeFile(wxArrayString& headers) const { headers.Add(wxT("#include <wx/choicebk.h>")); }

wxString ChoiceBookWrapper::GetWxClassName() const { return wxT("wxChoicebook"); }

wxString ChoiceBookWrapper::GetXRCPageClass() const { return wxT("choicebookpage"); }
