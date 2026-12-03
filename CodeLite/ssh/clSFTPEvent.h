//////////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////////
//
// Copyright            : (C) 2015 Eran Ifrah
// File name            : clSFTPEvent.h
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

#include "cl_command_event.h" // Base class: clCommandEvent

#include <cstdint>

class WXDLLIMPEXP_CL clSFTPEvent : public clCommandEvent
{
protected:
    wxString m_account;
    wxString m_localFile;
    wxString m_remoteFile;
    wxString m_newRemoteFile;
    int m_selectionStart = wxNOT_FOUND;
    int m_selectionEnd = wxNOT_FOUND;
    wxString m_content;
    uint64_t m_requestId = 0;

public:
    clSFTPEvent(wxEventType commandType = wxEVT_NULL, int winid = 0);
    clSFTPEvent(const clSFTPEvent&) = default;
    clSFTPEvent& operator=(const clSFTPEvent&) = delete;

    ~clSFTPEvent() override = default;
    wxEvent* Clone() const override { return new clSFTPEvent(*this); }

    void SetAccount(const wxString& account) { this->m_account = account; }
    void SetLocalFile(const wxString& localFile) { this->m_localFile = localFile; }
    void SetRemoteFile(const wxString& remoteFile) { this->m_remoteFile = remoteFile; }
    const wxString& GetAccount() const { return m_account; }
    const wxString& GetLocalFile() const { return m_localFile; }
    const wxString& GetRemoteFile() const { return m_remoteFile; }
    void SetNewRemoteFile(const wxString& newRemoteFile) { this->m_newRemoteFile = newRemoteFile; }
    const wxString& GetNewRemoteFile() const { return m_newRemoteFile; }
    void SetSelectionEnd(int selectionEnd) { this->m_selectionEnd = selectionEnd; }
    void SetSelectionStart(int selectionStart) { this->m_selectionStart = selectionStart; }
    int GetSelectionEnd() const { return m_selectionEnd; }
    int GetSelectionStart() const { return m_selectionStart; }
    void SetContent(const wxString& content) { this->m_content = content; }
    const wxString& GetContent() const { return m_content; }
    /// The ID of the request that this event answers, so a receiver can tell its own requests apart
    void SetRequestId(uint64_t requestId) { this->m_requestId = requestId; }
    uint64_t GetRequestId() const { return m_requestId; }
};

using clSFTPEventFunction = void (wxEvtHandler::*)(clSFTPEvent&);
#define clSFTPEventHandler(func) wxEVENT_HANDLER_CAST(clSFTPEventFunction, func)

wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_SAVE_FILE, clSFTPEvent);
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_RENAME_FILE, clSFTPEvent);
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_DELETE_FILE, clSFTPEvent);
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_OPEN_FILE, clSFTPEvent);
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_SESSION_OPENED, clSFTPEvent);
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_SESSION_CLOSED, clSFTPEvent);
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_FILE_READ, clSFTPEvent);

// Failed to read a remote file (e.g. missing file, or no connection).
// GetAccount() -> the account, GetRemoteFile() -> the file path, GetString() -> the error message
// GetInt() -> a `StatusCode` value (clResult.hpp): `StatusCode::kNotFound` if the file does not exist
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_FILE_READ_ERROR, clSFTPEvent);

// A remote file was downloaded (clSFTPManager::AsyncDownload). Fired on the EventNotifier.
// GetAccount() -> the account, GetRemoteFile() -> the remote file path, GetLocalFile() -> the local copy
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_FILE_DOWNLOADED, clSFTPEvent);

// Failed to download a remote file (clSFTPManager::AsyncDownload). Fired on the EventNotifier.
// GetAccount() -> the account, GetRemoteFile() -> the remote file path, GetString() -> the error message
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_FILE_DOWNLOAD_ERROR, clSFTPEvent);

// A connection is ready (clSFTPManager::AsyncAddConnection). Fired on the EventNotifier.
// GetRequestId() -> the value returned by AsyncAddConnection, GetAccount() -> the account
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_CONNECTED, clSFTPEvent);

// Failed to connect (clSFTPManager::AsyncAddConnection). Fired on the EventNotifier.
// GetRequestId() -> the value returned by AsyncAddConnection, GetAccount() -> the account,
// GetString() -> the error message
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_CONNECT_ERROR, clSFTPEvent);

// A remote folder was created (or already exists).
// GetAccount() -> the account, GetRemoteFile() -> the folder path
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_NEW_FOLDER_COMPLETED, clSFTPEvent);

// Failed to create a remote folder.
// GetAccount() -> the account, GetRemoteFile() -> the folder path, GetString() -> the error message
wxDECLARE_EXPORTED_EVENT(WXDLLIMPEXP_CL, wxEVT_SFTP_NEW_FOLDER_ERROR, clSFTPEvent);
