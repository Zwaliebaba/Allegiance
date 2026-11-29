#include "pch.h"
#include "Slideshow.h"
#include "Training.h"


//////////////////////////////////////////////////////////////////////////////
//
// Training Screen
//
//////////////////////////////////////////////////////////////////////////////

class PostTrainingSlideshow :
    public Slideshow
{
public:
    PostTrainingSlideshow (Modeler* pModeler, const std::string& strNamespace) :
    Slideshow (pModeler, strNamespace)
    {
    }

    ~PostTrainingSlideshow (void)
    {
    }

    void    Dismiss (void) override
    {
        Slideshow::Dismiss ();
        GetWindow ()->screen(ScreenIDTrainScreen);
    }

};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Screen> CreatePostTrainingSlideshow (Modeler* pModeler, const std::string& strNamespace)
{
    return new PostTrainingSlideshow (pModeler, strNamespace);
}
