#include "RelCacheTable.h"
#include <cstring>

RelCacheEntry* RelCacheTable::relCache[MAX_OPEN] = {nullptr};

/* get relation catalog entry for relId */
int RelCacheTable::getRelCatEntry(int relId, RelCatEntry *relCatBuf) {
  if (relId < 0 || relId >= MAX_OPEN)
    return E_OUTOFBOUND;

  if (relCache[relId] == nullptr)
    return E_RELNOTOPEN;

  *relCatBuf = relCache[relId]->relCatEntry;
  return SUCCESS;
}

int RelCacheTable::setRelCatEntry(int relId, RelCatEntry *relCatBuf) {


  if (relId < 0 || relId >= MAX_OPEN)
    return E_OUTOFBOUND;

  if (relCache[relId] == nullptr)
    return E_RELNOTOPEN;

  relCache[relId]->relCatEntry = *relCatBuf;

  relCache[relId]->dirty = true;

  return SUCCESS;
}


/* convert record to relation catalog entry */
void RelCacheTable::recordToRelCatEntry(Attribute *rec,
                                        RelCatEntry *relCatEntry) {
  strcpy(relCatEntry->relName, rec[0].sVal);
  relCatEntry->numAttrs = rec[1].nVal;
  relCatEntry->numRecs  = rec[2].nVal;
  relCatEntry->firstBlk = rec[3].nVal;
  relCatEntry->lastBlk  = rec[4].nVal;
  relCatEntry->numSlotsPerBlk = rec[5].nVal;
}

void RelCacheTable::relCatEntryToRecord(
        RelCatEntry *relCatEntry,
        Attribute *rec) {

    strcpy(rec[0].sVal, relCatEntry->relName);
    rec[1].nVal = relCatEntry->numAttrs;
    rec[2].nVal = relCatEntry->numRecs;
    rec[3].nVal = relCatEntry->firstBlk;
    rec[4].nVal = relCatEntry->lastBlk;
    rec[5].nVal = relCatEntry->numSlotsPerBlk;
}

int RelCacheTable::getSearchIndex(int relId, RecId* searchIndex) {
  if (relId < 0 || relId >= MAX_OPEN)
    return E_OUTOFBOUND;
  if (relCache[relId] == nullptr)
    return E_RELNOTOPEN;

  *searchIndex = relCache[relId]->searchIndex;
  return SUCCESS;
}

int RelCacheTable::setSearchIndex(int relId, RecId* searchIndex) {
  if (relId < 0 || relId >= MAX_OPEN)
    return E_OUTOFBOUND;
  if (relCache[relId] == nullptr)
    return E_RELNOTOPEN;

  relCache[relId]->searchIndex = *searchIndex;
  return SUCCESS;
}

int RelCacheTable::resetSearchIndex(int relId) {
  RecId searchIndex = {-1, -1};
  return setSearchIndex(relId, &searchIndex);
}
// #include "RelCacheTable.h"
// #include <cstring>

// RelCacheEntry* RelCacheTable::relCache[MAX_OPEN] = {nullptr};

// /* get relation catalog entry for relId */
// int RelCacheTable::getRelCatEntry(int relId, RelCatEntry *relCatBuf) {
//   if (relId < 0 || relId >= MAX_OPEN)
//     return E_OUTOFBOUND;

//   if (relCache[relId] == nullptr)
//     return E_RELNOTOPEN;

//   *relCatBuf = relCache[relId]->relCatEntry;
//   return SUCCESS;
// }

// int RelCacheTable::setRelCatEntry(int relId, RelCatEntry *relCatBuf) {


//   if (relId < 0 || relId >= MAX_OPEN)
//     return E_OUTOFBOUND;

//   if (relCache[relId] == nullptr)
//     return E_RELNOTOPEN;

//   relCache[relId]->relCatEntry = *relCatBuf;

//   relCache[relId]->dirty = true;

//   return SUCCESS;
// }


// /* convert record to relation catalog entry */
// void RelCacheTable::recordToRelCatEntry(Attribute *rec,
//                                         RelCatEntry *relCatEntry) {
//   strcpy(relCatEntry->relName, rec[0].sVal);
//   relCatEntry->numAttrs = rec[1].nVal;
//   relCatEntry->numRecs  = rec[2].nVal;
//   relCatEntry->firstBlk = rec[3].nVal;
//   relCatEntry->lastBlk  = rec[4].nVal;
//   relCatEntry->numSlotsPerBlk = rec[5].nVal;
// }

// void RelCacheTable::relCatEntryToRecord(
//         RelCatEntry *relCatEntry,
//         Attribute *rec) {

//     strcpy(rec[0].sVal, relCatEntry->relName);
//     rec[1].nVal = relCatEntry->numAttrs;
//     rec[2].nVal = relCatEntry->numRecs;
//     rec[3].nVal = relCatEntry->firstBlk;
//     rec[4].nVal = relCatEntry->lastBlk;
//     rec[5].nVal = relCatEntry->numSlotsPerBlk;
// }

// int RelCacheTable::getSearchIndex(int relId, RecId* searchIndex) {
//   if (relId < 0 || relId >= MAX_OPEN)
//     return E_OUTOFBOUND;
//   if (relCache[relId] == nullptr)
//     return E_RELNOTOPEN;

//   *searchIndex = relCache[relId]->searchIndex;
//   return SUCCESS;
// }

// int RelCacheTable::setSearchIndex(int relId, RecId* searchIndex) {
//   if (relId < 0 || relId >= MAX_OPEN)
//     return E_OUTOFBOUND;
//   if (relCache[relId] == nullptr)
//     return E_RELNOTOPEN;

//   relCache[relId]->searchIndex = *searchIndex;
//   return SUCCESS;
// }

// int RelCacheTable::resetSearchIndex(int relId) {
//   RecId searchIndex = {-1, -1};
//   return setSearchIndex(relId, &searchIndex);
// }
// // #include "RelCacheTable.h"
// // #include <cstring>

// // RelCacheEntry* RelCacheTable::relCache[MAX_OPEN];

// // int RelCacheTable::getRelCatEntry(int relId, RelCatEntry* relCatBuf) {
// //   if (relId < 0 || relId >= MAX_OPEN) {
// //     return E_OUTOFBOUND;
// //   }

// //   // if there's no entry at the rel-id
// //   if (relCache[relId] == nullptr) {
// //     return E_RELNOTOPEN;
// //   }

// //   // copy the value to the relCatBuf argument
// //   *relCatBuf = relCache[relId]->relCatEntry;

// //   return SUCCESS;
// // }
// // int RelCacheTable::setRelCatEntry(int relId, RelCatEntry* relCatBuf)
// // {
// //     if(relId < 0 || relId >= MAX_OPEN)
// //      {
// //     return E_OUTOFBOUND;
// //      }
// //      if(relCache[relId] == nullptr) 
// //      {
// //        return E_RELNOTOPEN;
// //      }
// //      relCache[relId]->relCatEntry = *relCatBuf;
// //       relCache[relId]->dirty = true;
// //   return SUCCESS;
// // }
// // /* Converts a relation catalog record to RelCatEntry struct
// //     We get the record as Attribute[] from the BlockBuffer.getRecord() function.
// // */
// // void RelCacheTable::recordToRelCatEntry(
// //     union Attribute record[RELCAT_NO_ATTRS],
// //     RelCatEntry* relCatEntry)
// //   {
// //   strcpy(relCatEntry->relName, record[RELCAT_REL_NAME_INDEX].sVal);
// //   relCatEntry->numAttrs = (int)record[RELCAT_NO_ATTRIBUTES_INDEX].nVal;
// //    relCatEntry->numRecs = (int)record[RELCAT_NO_RECORDS_INDEX].nVal;
// //    relCatEntry->firstBlk = (int)record[RELCAT_FIRST_BLOCK_INDEX].nVal;
// //    relCatEntry->lastBlk = (int)record[RELCAT_LAST_BLOCK_INDEX].nVal;
// //    relCatEntry->numSlotsPerBlk = (int)record[RELCAT_NO_SLOTS_PER_BLOCK_INDEX].nVal;
// // }
// // // STAGE 7
// // void RelCacheTable::relCatEntryToRecord(RelCatEntry* relCatEntry, union Attribute record[RELCAT_NO_ATTRS]) 
// // {
// //   strcpy(record[RELCAT_REL_NAME_INDEX].sVal,relCatEntry->relName);
// //   record[RELCAT_NO_ATTRIBUTES_INDEX].nVal = relCatEntry->numAttrs;
// //   record[RELCAT_NO_RECORDS_INDEX].nVal = relCatEntry->numRecs;
// //   record[RELCAT_FIRST_BLOCK_INDEX].nVal = relCatEntry->firstBlk;
// //   record[RELCAT_LAST_BLOCK_INDEX].nVal = relCatEntry->lastBlk;
// //   record[RELCAT_NO_SLOTS_PER_BLOCK_INDEX].nVal = relCatEntry->numSlotsPerBlk;
// // }
// // // STAGE 4
// // int RelCacheTable::getSearchIndex(int relId, RecId* searchIndex) {
// //   if (relId < 0 || relId >= MAX_OPEN) {
// //     return E_OUTOFBOUND;
// //   }

// //   // if there's no entry at the rel-id
// //   if (relCache[relId] == nullptr) {
// //     return E_RELNOTOPEN;
// //   }
// //   *searchIndex = relCache[relId]->searchIndex;
// //   return SUCCESS;
// // } 

// // int RelCacheTable::setSearchIndex(int relId, RecId* searchIndex) {
// //   if (relId < 0 || relId >= MAX_OPEN) {
// //     return E_OUTOFBOUND;
// //   }

// //   if (relCache[relId] == nullptr) {
// //     return E_RELNOTOPEN;
// //   }
// //   relCache[relId]->searchIndex = *searchIndex; 
// //   return SUCCESS;
// // }

// // int RelCacheTable::resetSearchIndex(int relId) {
// //   RecId reset = {-1, -1};
// //   return setSearchIndex(relId, &reset);
// // }