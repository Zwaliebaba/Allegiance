/*
**  Copyright (C) 1999 Microsoft Corporation. All Rights Reserved.
**
**  File:	MessageAction.h
**
**  Author:  
**
**  Description:
**      Header file for the training library "messageaction" interface.
**
**  History:
*/
#ifndef _MESSAGE_ACTION_H_
#define _MESSAGE_ACTION_H_

#ifndef _ACTION_H_
#include "Action.h"
#endif// _ACTION_H_

namespace Training
{
    //------------------------------------------------------------------------------
    // class definitions
    //------------------------------------------------------------------------------
    class MessageAction : public Action
    {
        public:
                    /* void */          MessageAction (void);
                    /* void */          MessageAction (const std::string message);
            virtual /* void */          ~MessageAction (void);
            void                Execute (void) override;
                    void                AddMessage (const std::string message);

        protected:
                    std::list<std::string>              m_messageList;
                    std::list<std::string>::iterator    m_iterator;
    };

    //------------------------------------------------------------------------------
}

#endif  //_MESSAGE_ACTION_H_
