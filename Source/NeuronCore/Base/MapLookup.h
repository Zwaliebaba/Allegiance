#pragma once

//////////////////////////////////////////////////////////////////////////////
//
// A std::map lookup that copies the value out
//
// What TMap::Find did, for the call sites that test and fetch in one
// expression (often inside ZVerify), over the std::map that replaced it.
//
//////////////////////////////////////////////////////////////////////////////

namespace MapLookup
{

// The value stored under _key, copied into _outValue. Returns false, and leaves _outValue as it was, if there
// is none.
template <class Map, class Value> bool Find(const Map& _map, const typename Map::key_type& _key, Value& _outValue)
{
  auto found = _map.find(_key);
  if (found == _map.end())
  {
    return false;
  }

  _outValue = found->second;
  return true;
}

} // namespace MapLookup
