#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// ExplosionGeo
//
//////////////////////////////////////////////////////////////////////////////

class ExplosionGeoImpl :
    public ExplosionGeo
{
private:
    //////////////////////////////////////////////////////////////////////////////
    //
    // Types
    //
    //////////////////////////////////////////////////////////////////////////////

    class ExplosionData : IObject {
    public:
        TRef<AnimatedImage> m_pimage;
        Vector              m_position;
        Vector              m_dposition;
        float               m_angle;
        float               m_timeStart;
        float               m_scale;
    };

    class ShockwaveData : IObject {
    public:
        TRef<Image>         m_pimageShockwave;
        Vector              m_position;
        Vector              m_dposition;
        Vector              m_forward;
        Vector              m_right;
        Color               m_color;
        float               m_timeStart;
        float               m_scale;
    };

    typedef std::list<ExplosionData> ExplosionDataList;

    //////////////////////////////////////////////////////////////////////////////
    //
    // Members
    //
    //////////////////////////////////////////////////////////////////////////////

    std::list<ShockwaveData>   m_listShockwave;
    std::vector<ExplosionDataList> m_vlistExplosion;

    //////////////////////////////////////////////////////////////////////////////
    //
    // Value Members
    //
    //////////////////////////////////////////////////////////////////////////////

    Number* GetTime() { return Number::Cast(GetChild(0)); }

public:
    ExplosionGeoImpl(Number* ptime) :
        ExplosionGeo(ptime),
        m_vlistExplosion(24)
    {
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Methods
    //
    //////////////////////////////////////////////////////////////////////////////

    void AddExplosion(
        const Vector&                 position,
        const Vector&                 forward,
        const Vector&                 right,
        const Vector&                 dposition,
		float                         radiusExplosion,
        float                         radiusShockWave,
        const Color&                  color,
        int                           countDecals,
        std::vector<TRef<AnimatedImage>>  vpimage,
        Image*                        pimageShockwave
    ) override {
        //
        // Add the shockwave
        //

		if (pimageShockwave != nullptr) {
			m_listShockwave.emplace_front();
			ShockwaveData& sdata = m_listShockwave.front();

			sdata.m_timeStart       = GetTime()->GetValue();
			sdata.m_pimageShockwave = pimageShockwave;
			sdata.m_color           = color;
			sdata.m_position        = position;
			sdata.m_dposition       = dposition;
			sdata.m_scale           = radiusShockWave;
			sdata.m_forward         = forward;
			sdata.m_right           = right;
		}

        //
        // Add the little explosions
        //

        int countImage = (int)vpimage.size();
        int indexImage = 0;

        for (int index = 0; index < countDecals; index++) {
            ExplosionDataList& list  = m_vlistExplosion[index];
            list.emplace_front();
            ExplosionData&     edata = list.front();

            edata.m_timeStart = GetTime()->GetValue() + index * 0.25f;
            edata.m_pimage    = vpimage[indexImage];
            edata.m_position  = position + Vector::RandomPosition(radiusExplosion * 0.5f);
            edata.m_dposition = dposition;
            edata.m_angle     = random(0, 2 * pi);
            edata.m_scale     = radiusExplosion;

            indexImage++;
            if (indexImage >= countImage) {
                indexImage = 0;
            }
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Value Methods
    //
    //////////////////////////////////////////////////////////////////////////////

    std::string GetFunctionName() override { return "ExplosionGeo"; }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Geometry Methods
    //
    //////////////////////////////////////////////////////////////////////////////

    float RenderShockwaves(Context* pcontext)
    {
        float fill = 0;

        auto iter = m_listShockwave.begin();

        while (iter != m_listShockwave.end()) {
            ShockwaveData& sdata = *iter;

            float time   = GetTime()->GetValue() - sdata.m_timeStart;
            float bright = 1.0f - time * time;

            if (bright <= 0) {
                iter = m_listShockwave.erase(iter);
            } else {
                float scale = time * sdata.m_scale;

                fill +=
                    pcontext->DrawDecal(
                        sdata.m_pimageShockwave->GetSurface(),
                        bright * sdata.m_color,
                        sdata.m_position + time * sdata.m_dposition,
                        scale * sdata.m_forward,
                        scale * sdata.m_right,
                        0,
                        0
                    );

                ++iter;
            }
        };

        return fill;
    }

    float RenderExplosions(
        Context*           pcontext,
        ExplosionDataList& list
    ) {
        float fill = 0;

        auto iter = list.begin();

        while (iter != list.end()) {
            ExplosionData& edata = *iter;

            float time = GetTime()->GetValue() - edata.m_timeStart;
            if (time >= 0) {
                int frame = (int)(time * 20.0f);

                if (frame >= edata.m_pimage->GetCount()) {
                    iter = list.erase(iter);
                    continue;
                } else {
                    fill +=
                        pcontext->DrawDecal(
                            edata.m_pimage->GetSurface(frame),
                            Color::White(),
                            edata.m_position + time * edata.m_dposition,
                            Vector::GetZero(),
                            Vector::GetZero(),
                            edata.m_scale,
                            edata.m_angle
                        );
                }
            }  

            ++iter;
        }

        return fill;
    }

    void Render(Context* pcontext) override
    {
        float fill = 0;
        
        fill += RenderShockwaves(pcontext);

        int count = (int)m_vlistExplosion.size();

        for (int index = 0; index < count; index++) {
            fill += RenderExplosions(pcontext, m_vlistExplosion[index]);

            //
            // If we have passed the fill limit throw away the rest of the explosions
            //

            if (fill > 2.0f) {
                for (int index2 = index + 1; index2 < count; index2++) {
                    m_vlistExplosion[index2].clear();
                }
                return;
            }
        }
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// ExplosionGeo Factory
//
//////////////////////////////////////////////////////////////////////////////

TRef<ExplosionGeo> CreateExplosionGeo(Number* ptime) 
{
    return new ExplosionGeoImpl(ptime);
}
