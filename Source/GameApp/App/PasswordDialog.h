#ifndef _passworddialog_h_
#define _passworddialog_h_

//////////////////////////////////////////////////////////////////////////////
//
// Password Dialog
//
//////////////////////////////////////////////////////////////////////////////

class PasswordDialogSink
{
public:
    virtual void OnCancelPassword() = 0;
    virtual void OnPassword(std::string strPassword) = 0;
};

TRef<IPopup> CreatePasswordPopup(PasswordDialogSink* psink, const std::string& strPassword, MissionInfo* pmission = nullptr);

#endif _passworddialog_h_
