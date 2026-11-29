#include "pch.h"

//////////////////////////////////////////////////////////////////////////////
//
// MapLookup::Find (NeuronCore/Base/MapLookup.h) and TMapListWrapper
// (NeuronCore/Utility/ListWrappers.h), the std::map replacements for TMap:
// what TMap::Find did, and the wrapper keeping TMap's descending key order and
// change event, which the team and game lists depend on.
//
//////////////////////////////////////////////////////////////////////////////

namespace MapLookupTests
{
  TEST_CLASS(Find)
  {
  public:
    TEST_METHOD(CopiesTheValueOut)
    {
      std::map<int, std::string> map{{1, "one"}, {2, "two"}};
      std::string value;
      Assert::IsTrue(MapLookup::Find(map, 2, value));
      AreEqualStr("two", value);
    }

    TEST_METHOD(LeavesTheValueAsItWasWhenTheKeyIsMissing)
    {
      std::map<int, int> map{{1, 10}};
      int value = 42;
      Assert::IsFalse(MapLookup::Find(map, 2, value));
      Assert::AreEqual(42, value);
    }

    TEST_METHOD(TakesAKeyThatConvertsToTheKeyType)
    {
      std::map<std::string, int> map{{"abc", 7}};
      int value = 0;
      Assert::IsTrue(MapLookup::Find(map, "abc", value));
      Assert::AreEqual(7, value);
    }
  };

  // Counts the changed events a list raises
  class ChangeCounter : public IEventSink
  {
  public:
    int changes = 0;

    bool OnEvent(IEventSource*) override
    {
      changes++;
      return true;
    }
  };

  TEST_CLASS(MapListWrapper)
  {
    char m_a = 'a', m_b = 'b', m_c = 'c';

    void Fill(TMapListWrapper<int, char*>& _list)
    {
      _list.Set(1, &m_a);
      _list.Set(3, &m_c);
      _list.Set(2, &m_b);
    }

  public:
    TEST_METHOD(ListsTheValuesByDescendingKey)
    {
      TMapListWrapper<int, char*> list;
      Fill(list);

      Assert::AreEqual(3, list.GetCount());
      Assert::IsTrue(list.GetItem(0) == &m_c);
      Assert::IsTrue(list.GetItem(1) == &m_b);
      Assert::IsTrue(list.GetItem(2) == &m_a);
      Assert::AreEqual(1, list.GetIndex(&m_b));
      Assert::IsTrue(list.GetNext(&m_c) == &m_b);
      Assert::IsTrue(list.GetNext(&m_a) == nullptr);
    }

    TEST_METHOD(IndexesOutsideTheListAsTMapDid)
    {
      TMapListWrapper<int, char*> list;
      Assert::IsTrue(list.GetItem(0) == nullptr);

      Fill(list);
      Assert::IsTrue(list.GetItem(3) == nullptr);
      Assert::IsTrue(list.GetItem(-1) == &m_c);
      Assert::AreEqual(-1, list.GetIndex(nullptr));
    }

    TEST_METHOD(SetReplacesTheValueUnderAKey)
    {
      TMapListWrapper<int, char*> list;
      list.Set(1, &m_a);
      list.Set(1, &m_b);

      char* value = nullptr;
      Assert::AreEqual(1, list.Count());
      Assert::IsTrue(list.Find(1, value));
      Assert::IsTrue(value == &m_b);
    }

    TEST_METHOD(RaisesTheChangedEventForEachChange)
    {
      TMapListWrapper<int, char*> list;
      TRef<ChangeCounter> counter = new ChangeCounter();
      list.GetChangedEvent()->AddSink(counter);

      Fill(list);
      Assert::AreEqual(3, counter->changes);

      list.Remove(2);
      Assert::AreEqual(4, counter->changes);

      list.Remove(2);  // not there: no change
      Assert::AreEqual(4, counter->changes);

      list.SetEmpty();
      Assert::AreEqual(5, counter->changes);
      Assert::AreEqual(0, list.GetCount());

      list.GetChangedEvent()->RemoveSink(counter);
    }

    TEST_METHOD(AnOwningListGivesOutItsPointersAndFreesOnRemove)
    {
      // Counts the live values, as the client's side and mission infos would be counted
      struct Tracked
      {
        int& liveCount;
        explicit Tracked(int& _liveCount) : liveCount(_liveCount) { liveCount++; }
        ~Tracked() { liveCount--; }
      };

      int liveCount = 0;
      {
        TMapListWrapper<int, std::unique_ptr<Tracked>> list;
        auto first = std::make_unique<Tracked>(liveCount);
        Tracked* firstView = first.get();
        list.Set(1, std::move(first));
        list.Set(2, std::make_unique<Tracked>(liveCount));
        Assert::AreEqual(2, liveCount);

        Tracked* found = nullptr;
        Assert::IsTrue(list.Find(1, found));
        Assert::IsTrue(found == firstView);
        Assert::IsTrue(list.GetItem(1) == firstView);
        Assert::AreEqual(1, list.GetIndex(firstView));

        list.Remove(1);
        Assert::AreEqual(1, liveCount);

        list.Set(2, std::make_unique<Tracked>(liveCount));  // replacing frees the old value
        Assert::AreEqual(1, liveCount);
      }
      Assert::AreEqual(0, liveCount);
    }
  };
}
