
#ifndef _GAMESITE_H_
#define _GAMESITE_H_

int GameSite::MessageBox(const std::string& strText, const std::string& strCaption, UINT nType)
{
    return GetWindow()->MessageBox(strText, strCaption, nType);
}

#endif
