//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////
//
// Copyright            : (C) 2026 The CodeLite Team
// File name            : AgentHost.hpp
//
// -------------------------------------------------------------------------
// A
//              _____           _      _     _ _
//             /  __ \         | |    | |   (_) |
//             | /  \/ ___   __| | ___| |    _| |_ ___
//             | |    / _ \ / _  |/ _ \ |   | | __/ _ )
//             | \__/\ (_) | (_| |  __/ |___| | ||  __/
//              \____/\___/ \__,_|\___\_____/_|\__\___|
//
//                                                  F i l e
//
//    This program is free software; you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation; either version 2 of the License, or
//    (at your option) any later version.
//
//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////

#pragma once

#include "AgentHostPage.hpp"
#include "plugin.h"

#include <optional>

class wxTerminalEvent;

class AgentHost : public IPlugin
{
public:
    AgentHost(IManager* manager);
    ~AgentHost() override;

    //--------------------------------------------
    // Abstract methods
    //--------------------------------------------
    void CreateToolBar(clToolBarGeneric* toolbar) override;
    /**
     * @brief Add plugin menu to the "Plugins" menu item in the menu bar
     */
    void CreatePluginMenu(wxMenu* pluginsMenu) override;

    /**
     * @brief Unplug the plugin. Perform here any cleanup needed (e.g. unbind events, destroy allocated windows)
     */
    void UnPlug() override;

protected:
    void OnSettings(wxCommandEvent& event);
    void ShowAgentTerminal(AgentType agent_type, const wxString& workingDirectory = wxEmptyString);
    /// The keyboard shortcuts changed: show the new one in the tooltip of the side bar button
    void OnShortcutsUpdated(clCommandEvent& event);
    void OnLaunchAgent(wxCommandEvent& event);
    void OnShowClaudeCode(wxCommandEvent& event);
    void OnShowCodex(wxCommandEvent& event);
    void OnShowKiroCli(wxCommandEvent& event);
    void OnShowOpenCode(wxCommandEvent& event);
    /// Ask the user which agent to launch. The suggested agent (the last one launched, or the first one installed) is
    /// selected.
    void ShowAgentsDialog();
    /// The page of the running agent `type` in the main book, or nullptr if it is not running
    AgentHostPage* FindByType(AgentType type) const;
    std::shared_ptr<std::function<void()>> m_showAgentsDialog;
};
