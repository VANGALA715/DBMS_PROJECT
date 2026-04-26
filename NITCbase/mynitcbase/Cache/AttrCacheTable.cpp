#include "AttrCacheTable.h"
#include <cstring>

AttrCacheEntry* AttrCacheTable::attrCache[MAX_OPEN] = {nullptr};
void AttrCacheTable::recordToAttrCatEntry(Attribute *rec,
                                          AttrCatEntry *attrCatEntry) {
    strcpy(attrCatEntry->relName,  rec[0].sVal);
    strcpy(attrCatEntry->attrName, rec[1].sVal);
    attrCatEntry->attrType    = (int)rec[2].nVal;
    attrCatEntry->primaryFlag = (int)rec[3].nVal;   // read from disk as-is
    attrCatEntry->rootBlock   = (int)rec[4].nVal;   // read from disk as-is
    attrCatEntry->offset      = (int)rec[5].nVal;
}
int AttrCacheTable::getAttrCatEntry(int relId, int attrOffset,
                                    AttrCatEntry *attrCatBuf) {
  if (relId < 0 || relId >= MAX_OPEN || attrCache[relId] == nullptr)
    return E_RELNOTOPEN;

  AttrCacheEntry *cur = attrCache[relId];
  while (cur != nullptr) {
    if (cur->attrCatEntry.offset == attrOffset) {
      *attrCatBuf = cur->attrCatEntry;
      return SUCCESS;
    }
    cur = cur->next;
  }
  return E_ATTRNOTEXIST;
}

int AttrCacheTable::getAttrCatEntry(int relId, char attrName[ATTR_SIZE],
                                    AttrCatEntry* attrCatBuf) {
  if (relId < 0 || relId >= MAX_OPEN)
    return E_OUTOFBOUND;
  if (attrCache[relId] == nullptr)
    return E_RELNOTOPEN;

  AttrCacheEntry *curr = attrCache[relId];
  while (curr != nullptr) {
    if (strcmp(curr->attrCatEntry.attrName, attrName) == 0) {
      *attrCatBuf = curr->attrCatEntry;
      return SUCCESS;
    }
    curr = curr->next;
  }
  return E_ATTRNOTEXIST;
}
void AttrCacheTable::attrCatEntryToRecord(
        AttrCatEntry *attrCatEntry,
        Attribute record[ATTRCAT_NO_ATTRS])
{
    // 0 -> RelName
    strcpy(record[0].sVal, attrCatEntry->relName);

    // 1 -> attrName
    strcpy(record[1].sVal, attrCatEntry->attrName);

    // 2 -> AttrType
    record[2].nVal = attrCatEntry->attrType;

    // 3 -> PrimaryFlag
    record[3].nVal = attrCatEntry->primaryFlag ? 1 : 0;

    // 4 -> RootBlock
    record[4].nVal = attrCatEntry->rootBlock;

    // 5 -> Offset
    record[5].nVal = attrCatEntry->offset;
}
// int AttrCacheTable::setSearchIndex(int relId, char attrName[ATTR_SIZE], IndexId *searchIndex) {
//     if (relId < 0 || relId >= MAX_OPEN)
//         return E_OUTOFBOUND;

//     if (!attrCache[relId] || attrCache[relId]->attrCatEntry.relName[0] == '\0') // free entry check
//         return E_RELNOTOPEN;

//     AttrCacheEntry *curr = attrCache[relId];
//     while (curr) {
//         if (strcmp(curr->attrCatEntry.attrName, attrName) == 0) {
//             curr->searchIndex = *searchIndex; // copy the IndexId
//             return SUCCESS;
//         }
//         curr = curr->next;
//     }

//     return E_ATTRNOTEXIST;
// }

// int AttrCacheTable::setSearchIndex(int relId, int attrOffset, IndexId *searchIndex) {
//     if (relId < 0 || relId >= MAX_OPEN)
//         return E_OUTOFBOUND;

//     if (!attrCache[relId] || attrCache[relId]->attrCatEntry.relName[0] == '\0')
//         return E_RELNOTOPEN;

//     AttrCacheEntry *curr = attrCache[relId];
//     while (curr) {
//         if (curr->attrCatEntry.offset == attrOffset) {
//             curr->searchIndex = *searchIndex;
//             return SUCCESS;
//         }
//         curr = curr->next;
//     }

//     return E_ATTRNOTEXIST;
// }
// int AttrCacheTable::resetSearchIndex(int relId, char attrName[ATTR_SIZE]) {
//     IndexId idx = {-1, -1}; // reset value
//     return setSearchIndex(relId, attrName, &idx);
// }

// int AttrCacheTable::resetSearchIndex(int relId, int attrOffset) {
//     IndexId idx = {-1, -1}; // reset value
//     return setSearchIndex(relId, attrOffset, &idx);
// }

int AttrCacheTable::getSearchIndex(int relId,
                                   char attrName[ATTR_SIZE],
                                   IndexId *searchIndex)
{
    //Check bounds
    if (relId < 0 || relId >= MAX_OPEN)
        return E_OUTOFBOUND;

    //Check if relation is open
    if (attrCache[relId] == nullptr)
        return E_RELNOTOPEN;

    //Traverse linked list
    AttrCacheEntry *curr = attrCache[relId];

    while (curr != nullptr)
    {
        if (strcmp(curr->attrCatEntry.attrName, attrName) == 0)
        {
            //Copy search index
            *searchIndex = curr->searchIndex;
            return SUCCESS;
        }
        curr = curr->next;
    }

    return E_ATTRNOTEXIST;
}

int AttrCacheTable::getSearchIndex(int relId,
                                   int attrOffset,
                                   IndexId *searchIndex)
{
    //Check bounds
    if (relId < 0 || relId >= MAX_OPEN)
        return E_OUTOFBOUND;

    //Check if relation is open
    if (attrCache[relId] == nullptr)
        return E_RELNOTOPEN;

    //Traverse linked list
    AttrCacheEntry *curr = attrCache[relId];

    while (curr != nullptr)
    {
        if (curr->attrCatEntry.offset == attrOffset)
        {
            //Copy search index
            *searchIndex = curr->searchIndex;
            return SUCCESS;
        }
        curr = curr->next;
    }

    return E_ATTRNOTEXIST;
}

int AttrCacheTable::setSearchIndex(int relId,
                                   char attrName[ATTR_SIZE],
                                   IndexId *searchIndex)
{
    //Check bounds
    if (relId < 0 || relId >= MAX_OPEN)
        return E_OUTOFBOUND;

    //Check if relation is open
    if (attrCache[relId] == nullptr)
        return E_RELNOTOPEN;

    //Traverse all attributes of relation
    AttrCacheEntry *curr = attrCache[relId];

    while (curr != nullptr)
    {
        //Match attribute name
        if (strcmp(curr->attrCatEntry.attrName, attrName) == 0)
        {
            //Copy searchIndex
            curr->searchIndex = *searchIndex;
            return SUCCESS;
        }
        curr = curr->next;
    }

    return E_ATTRNOTEXIST;
}

int AttrCacheTable::setSearchIndex(int relId,
                                   int attrOffset,
                                   IndexId *searchIndex)
{
  // relId check
  if (relId < 0 || relId >= MAX_OPEN) {
    return E_OUTOFBOUND;
  }

  // relation open check
  if (attrCache[relId] == nullptr) {
    return E_RELNOTOPEN;
  }

  // traverse attributes
  for (AttrCacheEntry *entry = attrCache[relId];
       entry != nullptr;
       entry = entry->next)
  {
    if (entry->attrCatEntry.offset == attrOffset)
    {
      // copy searchIndex
      entry->searchIndex = *searchIndex;
      return SUCCESS;
    }
  }

  return E_ATTRNOTEXIST;
}

int AttrCacheTable::resetSearchIndex(int relId,
                                     char attrName[ATTR_SIZE])
{
    //Step 1: create invalid index
    IndexId idx = {-1, -1};

    //Step 2: call setSearchIndex
    return AttrCacheTable::setSearchIndex(relId, attrName, &idx);
}

int AttrCacheTable::resetSearchIndex(int relId,
                                     int attrOffset)
{
    //Step 1: create invalid index
    IndexId idx = {-1, -1};

    //Step 2: call setSearchIndex
    return AttrCacheTable::setSearchIndex(relId, attrOffset, &idx);
}
// Stage 11
int AttrCacheTable::setAttrCatEntry(int relId,int attrOffset, AttrCatEntry *attrCatBuf) {

  if(relId < 0 || relId >= MAX_OPEN) {
    return E_OUTOFBOUND;
  }

  if(attrCache[relId] == nullptr) {
    return E_RELNOTOPEN;
  }

  for(AttrCacheEntry *entry = attrCache[relId]; entry != nullptr; entry = entry->next)
  {
    if(entry->attrCatEntry.offset == attrOffset )
    {
      // copy the attrCatBuf to the corresponding Attribute Catalog entry in
      // the Attribute Cache Table.
       entry->attrCatEntry = *attrCatBuf;
      // set the dirty flag 
         entry->dirty = true;

      return SUCCESS;
    }
  }

  return E_ATTRNOTEXIST;
}
int AttrCacheTable::setAttrCatEntry(int relId, char attrName[ATTR_SIZE], AttrCatEntry *attrCatBuf) {

  if(relId < 0 || relId >= MAX_OPEN) {
    return E_OUTOFBOUND;
  }

  if(attrCache[relId] == nullptr) {
    return E_RELNOTOPEN;
  }

  for(AttrCacheEntry *entry = attrCache[relId]; entry != nullptr; entry = entry->next)
  {
    if(strcmp(entry->attrCatEntry.attrName,attrName) == 0)
    {
      entry->attrCatEntry = *attrCatBuf;

      // set the dirty flag 
      entry->dirty = true;
      return SUCCESS;
    }
  }

  return E_ATTRNOTEXIST;
}
// #include "AttrCacheTable.h"
// #include <cstring>

// AttrCacheEntry* AttrCacheTable::attrCache[MAX_OPEN];
// // STAGE 4
// int AttrCacheTable::getAttrCatEntry(int relId, char attrName[ATTR_SIZE], AttrCatEntry* attrCatBuf) {
//      if (relId <  0 || relId >= MAX_OPEN )
//       return E_OUTOFBOUND;

//       if( attrCache[relId] == nullptr )
//       return E_RELNOTOPEN;

//    for (AttrCacheEntry* entry = attrCache[relId]; entry != nullptr; entry = entry->next)
//     {
//     if (strcmp(entry->attrCatEntry.attrName, attrName) == 0 ) {
//       *attrCatBuf = entry->attrCatEntry;
//       return SUCCESS;
//     }
//   }

//   // there is no attribute at this offset
//   return E_ATTRNOTEXIST;
// }


// //STAGE 3 (needed in stage 4 too )
// int AttrCacheTable::getAttrCatEntry(int relId, int attrOffset, AttrCatEntry* attrCatBuf) {
//       if (relId <  0 || relId >= MAX_OPEN )
//       return E_OUTOFBOUND;

//       if( attrCache[relId] == nullptr )
//       return E_RELNOTOPEN;

//   for (AttrCacheEntry* entry = attrCache[relId]; entry != nullptr; entry = entry->next) {
//     if (entry->attrCatEntry.offset == attrOffset) {
//       *attrCatBuf = entry->attrCatEntry;
//       return SUCCESS;
//     }
//   }

//   // there is no attribute at this offset
//   return E_ATTRNOTEXIST;
// }

// /* Converts a attribute catalog record to AttrCatEntry struct
//     We get the record as Attribute[] from the BlockBuffer.getRecord() function.
//     This function will convert that to a struct AttrCatEntry type.
// */
// void AttrCacheTable::recordToAttrCatEntry(union Attribute record[ATTRCAT_NO_ATTRS], AttrCatEntry* attrCatEntry)
//  {
//   strcpy(attrCatEntry->relName, record[ATTRCAT_REL_NAME_INDEX].sVal);

// strcpy(attrCatEntry->attrName,record[ATTRCAT_ATTR_NAME_INDEX].sVal);

// attrCatEntry->attrType = (int) record[ATTRCAT_ATTR_TYPE_INDEX].nVal;

// attrCatEntry->offset = (int) record[ATTRCAT_OFFSET_INDEX].nVal;
// // Stage 10
// attrCatEntry->rootBlock = (int) record[ATTRCAT_ROOT_BLOCK_INDEX].nVal;
// }
// int AttrCacheTable::getSearchIndex(int relId, char attrName[ATTR_SIZE], IndexId *searchIndex)
// {
//     if (relId < 0 || relId >= MAX_OPEN) {
//         return E_OUTOFBOUND;
//     }

//     if (attrCache[relId] == nullptr) {
//         return E_RELNOTOPEN;
//     }

//     for (AttrCacheEntry* entry = attrCache[relId]; entry != nullptr; entry = entry->next)
//     {
//         if (strcmp(entry->attrCatEntry.attrName, attrName) == 0)
//         {
//             *searchIndex = entry->searchIndex;
//             return SUCCESS;
//         }
//     }

//     return E_ATTRNOTEXIST;
// }
// int AttrCacheTable::getSearchIndex(int relId, int attrOffset, IndexId *searchIndex)
// {
//     // Check relId bounds
//     if (relId < 0 || relId >= MAX_OPEN) {
//         return E_OUTOFBOUND;
//     }

//     // Check if relation is open
//     if (attrCache[relId] == nullptr) {
//         return E_RELNOTOPEN;
//     }

//     // Traverse attributes of the relation
//     AttrCacheEntry *entry = attrCache[relId];

//     while (entry != NULL)
//     {
//         if (entry->attrCatEntry.offset == attrOffset)
//         {
//             *searchIndex = entry->searchIndex;
//             return SUCCESS;
//         }

//         entry = entry->next;
//     }

//     return E_ATTRNOTEXIST;
// }
// int AttrCacheTable::setSearchIndex(int relId, char attrName[ATTR_SIZE], IndexId *searchIndex)
// {
//     if (relId < 0 || relId >= MAX_OPEN) {
//         return E_OUTOFBOUND;
//     }

//     if (attrCache[relId] == nullptr) {
//         return E_RELNOTOPEN;
//     }

//     for (AttrCacheEntry* entry = attrCache[relId]; entry != nullptr; entry = entry->next)
//     {
//         if (strcmp(entry->attrCatEntry.attrName, attrName) == 0)
//         {
//             entry->searchIndex = *searchIndex;
//             return SUCCESS;
//         }
//     }

//     return E_ATTRNOTEXIST;
// }
// int AttrCacheTable::setSearchIndex(int relId, int attrOffset, IndexId *searchIndex)
// {
//     if (relId < 0 || relId >= MAX_OPEN) {
//         return E_OUTOFBOUND;
//     }

//     if (attrCache[relId] == nullptr) {
//         return E_RELNOTOPEN;
//     }

//     for (AttrCacheEntry* entry = attrCache[relId]; entry != nullptr; entry = entry->next)
//     {
//         if (entry->attrCatEntry.offset == attrOffset)
//         {
//             entry->searchIndex = *searchIndex;
//             return SUCCESS;
//         }
//     }

//     return E_ATTRNOTEXIST;
// }
// int AttrCacheTable::resetSearchIndex(int relId, char attrName[ATTR_SIZE])
// {
//     IndexId invalidIndex;
//     invalidIndex.block = -1;
//     invalidIndex.index = -1;
//     return setSearchIndex(relId, attrName, &invalidIndex);
// }

// int AttrCacheTable::resetSearchIndex(int relId, int attrOffset)
// {
//     IndexId invalidIndex;
//     invalidIndex.block = -1;
//     invalidIndex.index = -1;
//     return setSearchIndex(relId, attrOffset, &invalidIndex);
// }