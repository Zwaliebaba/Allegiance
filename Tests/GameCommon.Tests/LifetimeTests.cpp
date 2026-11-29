#include "pch.h"

#include <filesystem>
#include <vector>

//////////////////////////////////////////////////////////////////////////////
//
// IGC object lifetime. A whole mission is built the way the server builds
// one: a static core, sides, generated sectors with their stations,
// asteroids and alephs, a ship with a weapon, and a missile from it at a
// station. Then it is torn down, Terminate and delete, and every object the
// test kept a reference to is released. Each release must be the last, so
// nothing in the simulation still holds the object.
//
// It needs built art: the core's hull types load their .cvh collision hulls,
// which the art build makes from the models. CI runs it in the art job,
// against out/Artwork, through ALLEGIANCE_TEST_ART; locally it looks in
// out/Artwork too (the repository's Artwork/ has the core but no hulls).
//
//////////////////////////////////////////////////////////////////////////////

namespace LifetimeTests
{
  // The site answers nothing; its thing and cluster sites are IGC's inert defaults, as on a headless server
  class TestSite : public IIgcSite
  {
  };

  std::filesystem::path ArtFolder()
  {
    char path[MAX_PATH];
    DWORD length = GetEnvironmentVariableA("ALLEGIANCE_TEST_ART", path, MAX_PATH);
    if (length > 0 && length < MAX_PATH)
    {
      return std::filesystem::path(path);
    }

    // The art build's output, next to the build's
    return std::filesystem::path(__FILE__).parent_path().parent_path().parent_path() / "out" / "Artwork";
  }

  bool HasCollisionHulls(const std::filesystem::path& _art)
  {
    std::error_code error;
    for (auto it = std::filesystem::recursive_directory_iterator(_art, error); it != std::filesystem::recursive_directory_iterator(); it.increment(error))
    {
      if (error)
      {
        return false;
      }
      if (it->path().extension() == ".cvh")
      {
        return true;
      }
    }
    return false;
  }

  // A failed ZAssert becomes a test failure that says which one. With no application object it is a
  // __debugbreak, which kills the test host, and vstest then reports the test only as not executed.
  class AssertingApp : public Win32App
  {
  public:
    bool OnAssert(const char* _expression, const char* _file, int _line, const char* _module) override
    {
      Assert::Fail(Wide(std::string("ZAssert failed: ") + _expression + " (" + _file + ":" + std::to_string(_line) + ")").c_str());
      return false;
    }
  };

  // The test's own references, released at the end
  class Holder
  {
  public:
    template <class List> void HoldAll(const List* _list)
    {
      for (auto* link = _list->first(); link != nullptr; link = link->next())
      {
        Hold(link->data());
      }
    }

    void Hold(IbaseIGC* _object)
    {
      _object->AddRef();
      m_objects.push_back(_object);
    }

    size_t Count() const { return m_objects.size(); }

    // Releases each one, the last held first, and reports any that something else still held. Holders
    // were taken after what they hold (models after their cluster and side), so a model's reference to
    // its cluster is gone before the cluster is checked, and what is left is a holder outside the test.
    void ReleaseAllAndCheck()
    {
      for (auto it = m_objects.rbegin(); it != m_objects.rend(); ++it)
      {
        IbaseIGC* object = *it;
        ObjectType type = object->GetObjectType();
        bool isPart = type >= OT_partBegin && type <= OT_partEnd;   // parts have no ID (GetObjectID asserts)
        std::string what = "object type " + std::to_string(type) + (isPart ? "" : " id " + std::to_string(object->GetObjectID()));
        DWORD left = object->Release();
        Assert::AreEqual<DWORD>(0, left, Wide(what + " is still held after its mission was deleted").c_str());
      }
      m_objects.clear();
    }

  private:
    std::vector<IbaseIGC*> m_objects;
  };

  TEST_CLASS(Mission)
  {
  public:
    TEST_METHOD(TornDownWithNothingLeftHoldingItsObjects)
    {
      // For the life of the process: ~Win32App leaves g_papp pointing at it
      static AssertingApp* g_app = new AssertingApp();
      (void)g_app;

      std::filesystem::path art = ArtFolder();
      Assert::IsTrue(std::filesystem::exists(art / "Data" / "static_core.igc"),
                     Wide("no static core under " + art.string() + " (set ALLEGIANCE_TEST_ART to built art)").c_str());
      Assert::IsTrue(HasCollisionHulls(art), Wide("no .cvh collision hulls under " + art.string() + ": build the art first").c_str());
      UTL::SetArtPath(art.string().c_str());

      TRef<TestSite> site = new TestSite();
      Time now = Time::Now();

      ImissionIGC* mission = CreateMission();
      MissionParams params;
      params.nTeams = 2;
      mission->SetMissionParams(&params);
      mission->Initialize(now, site);
      Assert::IsTrue(LoadIGCStaticCore(IGC_STATIC_CORE_FILENAME, mission, false) > 0, L"the static core loads");

      // Each side's civilization, which the server picks before it makes the sides (CFSMission::SetCiv)
      Assert::IsTrue(mission->GetCivilizations()->n() > 0, L"the core has civilizations");
      CivID civilization = mission->GetCivilizations()->first()->data()->GetObjectID();
      for (SideID sideID = 0; sideID < params.nTeams; sideID++)
      {
        params.rgCivID[sideID] = civilization;
      }
      mission->SetMissionParams(&params);

      char sideNames[c_cSidesMax][c_cbSideName] = {"Yellow", "Blue"};
      mission->UpdateSides(now, &params, sideNames);
      mission->GenerateMission(now, &params, nullptr, nullptr);

      Holder held;
      held.HoldAll(mission->GetSides());
      held.HoldAll(mission->GetClusters());
      held.HoldAll(mission->GetStations());
      held.HoldAll(mission->GetAsteroids());
      held.HoldAll(mission->GetWarps());
      Assert::IsTrue(mission->GetClusters()->n() > 0, L"the mission has sectors");
      Assert::IsTrue(mission->GetStations()->n() > 0, L"the mission has stations");

      // A ship of the first hull type on the first side, in the first station's sector
      IstationIGC* station = mission->GetStations()->first()->data();
      IclusterIGC* cluster = station->GetCluster();
      IhullTypeIGC* hullType = mission->GetHullTypes()->first()->data();

      DataShipIGC shipData = {};
      shipData.shipID = mission->GenerateNewShipID();
      shipData.hullID = hullType->GetObjectID();
      shipData.sideID = mission->GetSides()->first()->data()->GetObjectID();
      shipData.pilotType = c_ptWingman;
      shipData.nParts = 0;
      shipData.baseObjectID = NA;
      Bounded::Copy(shipData.name, "lifetime");
      IshipIGC* ship = (IshipIGC*)mission->CreateObject(now, OT_ship, &shipData, sizeof(shipData));
      Assert::IsNotNull(ship, L"the ship is created");
      held.Hold(ship);
      ship->Release();  // CreateObject's reference; the mission's lists hold it now

      ship->SetPosition(station->GetPosition() + Vector(500.0f, 0.0f, 0.0f));
      ship->SetCluster(cluster);

      // A weapon in the first mount that takes one
      for (PartTypeLinkIGC* link = mission->GetPartTypes()->first(); link != nullptr; link = link->next())
      {
        IpartTypeIGC* partType = link->data();
        if (hullType->GetMaxWeapons() > 0 && hullType->CanMount(partType, 0))
        {
          IpartIGC* part = ship->CreateAndAddPart(partType, 0, 0x7fff);
          if (part != nullptr)
          {
            held.Hold(part);
          }
          break;
        }
      }

      // A missile from the ship at the station: missile, launcher and target hold one another
      for (ExpendableTypeLinkIGC* link = mission->GetExpendableTypes()->first(); link != nullptr; link = link->next())
      {
        if (link->data()->GetObjectType() == OT_missileType)
        {
          DataMissileIGC missileData = {};
          missileData.position = ship->GetPosition();
          missileData.velocity = Vector(0.0f, 0.0f, 0.0f);
          missileData.forward = Vector(-1.0f, 0.0f, 0.0f);
          missileData.pmissiletype = (ImissileTypeIGC*)link->data();
          missileData.pLauncher = ship;
          missileData.pTarget = station;
          missileData.pCluster = cluster;
          missileData.lock = 1.0f;
          missileData.missileID = mission->GenerateNewMissileID();
          missileData.bDud = false;
          IbaseIGC* missile = mission->CreateObject(now, OT_missile, &missileData, sizeof(missileData));
          Assert::IsNotNull(missile, L"the missile is created");
          held.Hold(missile);
          missile->Release();
          break;
        }
      }

      // A second ship with a damage track, left for the mission's Terminate, which moves ships out with
      // SetMission(nullptr) rather than terminating them: the client's path, and the one that has to free
      // the track while the mission's track set still exists
      DataShipIGC passengerData = shipData;
      passengerData.shipID = mission->GenerateNewShipID();
      Bounded::Copy(passengerData.name, "passenger");
      IshipIGC* passenger = (IshipIGC*)mission->CreateObject(now, OT_ship, &passengerData, sizeof(passengerData));
      Assert::IsNotNull(passenger, L"the second ship is created");
      held.Hold(passenger);
      passenger->Release();
      passenger->SetPosition(station->GetPosition() + Vector(-500.0f, 0.0f, 0.0f));
      passenger->SetCluster(cluster);
      passenger->CreateDamageTrack();

      Assert::IsTrue(held.Count() > 10, L"the test holds the objects it checks");

      // Torn down in the server's order: ~CFSShip terminates the ship, then ~CFSMission the mission
      ship->Terminate();
      mission->Terminate();
      delete mission;

      held.ReleaseAllAndCheck();
    }
  };
}
