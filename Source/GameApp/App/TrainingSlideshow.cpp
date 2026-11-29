#include "pch.h"
#include "Slideshow.h"
#include "Training.h"


//////////////////////////////////////////////////////////////////////////////
//
// Training Screen
//
//////////////////////////////////////////////////////////////////////////////

class TrainingSlideshow :
    public Slideshow,
    public EventTargetContainer<TrainingSlideshow>
{
private:
    int                 m_iMission;

public:
    TrainingSlideshow (Modeler* pModeler, const std::string& strNamespace, int iMission) : 
    Slideshow (pModeler, strNamespace),
    m_iMission (iMission)
    {
    }

    ~TrainingSlideshow (void)
    {
    }

    void    Dismiss (void) override
    {
        Slideshow::Dismiss ();

        // pop up the Connecting... dialog.   
        GetWindow()->SetWaitCursor();

        // open up a dialog to let the player know the world hasn't ended
        TRef<IMessageBox>   pMsgBox = CreateMessageBox ("Training simulation initiated...", nullptr, false);            
        GetWindow ()->GetPopupContainer ()->OpenPopup (pMsgBox, false);

        // pause to let the "starting..." box draw itself
        AddEventTarget (&TrainingSlideshow::OnSwitchOut, GetWindow(), 0.1f);
    }

    bool OnSwitchOut (void)
    {
        GetWindow ()->StartTraining (m_iMission);
        return false;
    }

};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Screen> CreateTrainingSlideshow (Modeler* pModeler, const std::string& strNamespace, int iMissionIndex)
{
    return new TrainingSlideshow (pModeler, strNamespace, iMissionIndex);
}
