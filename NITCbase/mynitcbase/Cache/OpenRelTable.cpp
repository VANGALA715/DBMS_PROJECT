#include "OpenRelTable.h"
#include "RelCacheTable.h"
#include "AttrCacheTable.h"
#include "../BlockAccess/BlockAccess.h"
#include <cstring>
#include <cstdlib>
#include <cstdio>
OpenRelTableMetaInfo OpenRelTable::tableMetaInfo[MAX_OPEN];

/*
 Constructor:
 Initializes caches and preloads RELATIONCAT and ATTRIBUTECAT
*/
OpenRelTable::OpenRelTable() {

  // *** BUG FIX: Initialize ALL tableMetaInfo entries as free.
  // Without this the destructor's `if (!tableMetaInfo[i].free)` check reads
  // garbage, calling closeRel() on slots that were never opened.
  for (int i = 0; i < MAX_OPEN; i++) {
    tableMetaInfo[i].free = true;
    RelCacheTable::relCache[i] = nullptr;
    AttrCacheTable::attrCache[i] = nullptr;
  }

  /* ---------- Load RELATIONCAT ---------- */
  RecBuffer relCatBuf(RELCAT_BLOCK);

  Attribute relRec[RELCAT_NO_ATTRS];
  relCatBuf.getRecord(relRec, RELCAT_SLOTNUM_FOR_RELCAT);

  RelCacheEntry *relCatEntry =
      (RelCacheEntry *)malloc(sizeof(RelCacheEntry));
  if (!relCatEntry) return;

  RelCacheTable::recordToRelCatEntry(
      relRec, &relCatEntry->relCatEntry);

  relCatEntry->recId.block = RELCAT_BLOCK;
  relCatEntry->recId.slot  = RELCAT_SLOTNUM_FOR_RELCAT;
  relCatEntry->dirty = false;
  relCatEntry->searchIndex = {-1, -1};

  RelCacheTable::relCache[RELCAT_RELID] = relCatEntry;

  /* ---------- Load ATTRIBUTECAT ---------- */
  relCatBuf.getRecord(relRec, RELCAT_SLOTNUM_FOR_ATTRCAT);

  RelCacheEntry *attrCatEntry =
      (RelCacheEntry *)malloc(sizeof(RelCacheEntry));
  if (!attrCatEntry) return;

  RelCacheTable::recordToRelCatEntry(
      relRec, &attrCatEntry->relCatEntry);

  attrCatEntry->recId.block = RELCAT_BLOCK;
  attrCatEntry->recId.slot  = RELCAT_SLOTNUM_FOR_ATTRCAT;
  attrCatEntry->dirty = false;
  attrCatEntry->searchIndex = {-1, -1};

  RelCacheTable::relCache[ATTRCAT_RELID] = attrCatEntry;

  /* ---------- Attribute cache for RELATIONCAT and ATTRIBUTECAT ---------- */
  RecBuffer attrBuf(ATTRCAT_BLOCK);
  HeadInfo h;
  attrBuf.getHeader(&h);

  AttrCacheEntry *relHead = nullptr, *relPrev = nullptr;
  AttrCacheEntry *attrHead = nullptr, *attrPrev = nullptr;

  for (int i = 0; i < h.numSlots; i++) {

    Attribute a[ATTRCAT_NO_ATTRS];
    attrBuf.getRecord(a, i);

    /* RELATIONCAT attributes */
    if (strcmp(a[ATTRCAT_REL_NAME_INDEX].sVal,
               RELCAT_RELNAME) == 0) {

      AttrCacheEntry *e =
          (AttrCacheEntry *)malloc(sizeof(AttrCacheEntry));
      if (!e) continue;

      AttrCacheTable::recordToAttrCatEntry(a, &e->attrCatEntry);

      e->recId.block = ATTRCAT_BLOCK;
      e->recId.slot  = i;
      e->dirty = false;
      e->searchIndex = {-1, -1};
      e->next = nullptr;

      if (!relHead) relHead = e;
      else relPrev->next = e;
      relPrev = e;
    }

    /* ATTRIBUTECAT attributes */
    if (strcmp(a[ATTRCAT_REL_NAME_INDEX].sVal,
               ATTRCAT_RELNAME) == 0) {

      AttrCacheEntry *e =
          (AttrCacheEntry *)malloc(sizeof(AttrCacheEntry));
      if (!e) continue;

      AttrCacheTable::recordToAttrCatEntry(a, &e->attrCatEntry);

      e->recId.block = ATTRCAT_BLOCK;
      e->recId.slot  = i;
      e->dirty = false;
      e->searchIndex = {-1, -1};
      e->next = nullptr;

      if (!attrHead) attrHead = e;
      else attrPrev->next = e;
      attrPrev = e;
    }
  }

  AttrCacheTable::attrCache[RELCAT_RELID]  = relHead;
  AttrCacheTable::attrCache[ATTRCAT_RELID] = attrHead;
}

/*
 Destructor:
 Writes back dirty entries and frees all cache memory
*/
OpenRelTable::~OpenRelTable()
{
    // Close all open user relations (skip 0=RELCAT, 1=ATTRCAT)
    for (int i = 2; i < MAX_OPEN; ++i)
    {
        if (!tableMetaInfo[i].free)
            OpenRelTable::closeRel(i);
    }

    /******** Write back ATTRIBUTECAT relation cache entry ********/
    if (RelCacheTable::relCache[ATTRCAT_RELID]->dirty == true)
    {
        RelCatEntry relCatBuffer;
        RelCacheTable::getRelCatEntry(ATTRCAT_RELID, &relCatBuffer);

        Attribute relCatRecord[RELCAT_NO_ATTRS];
        RelCacheTable::relCatEntryToRecord(&relCatBuffer, relCatRecord);

        RecId recId = RelCacheTable::relCache[ATTRCAT_RELID]->recId;
        RecBuffer relCatBlock(recId.block);
        relCatBlock.setRecord(relCatRecord, recId.slot);
    }
    free(RelCacheTable::relCache[ATTRCAT_RELID]);
    RelCacheTable::relCache[ATTRCAT_RELID] = nullptr;

    /******** Write back RELATIONCAT relation cache entry ********/
    if (RelCacheTable::relCache[RELCAT_RELID]->dirty == true)
    {
        RelCatEntry relCatBuffer;
        RelCacheTable::getRelCatEntry(RELCAT_RELID, &relCatBuffer);

        Attribute relCatRecord[RELCAT_NO_ATTRS];
        RelCacheTable::relCatEntryToRecord(&relCatBuffer, relCatRecord);

        RecId recId = RelCacheTable::relCache[RELCAT_RELID]->recId;
        RecBuffer relCatBlock(recId.block);
        relCatBlock.setRecord(relCatRecord, recId.slot);
    }
    free(RelCacheTable::relCache[RELCAT_RELID]);
    RelCacheTable::relCache[RELCAT_RELID] = nullptr;

    /******** Free attribute cache lists of RELCAT and ATTRCAT ********/
    for (int relId = RELCAT_RELID; relId <= ATTRCAT_RELID; ++relId)
    {
        AttrCacheEntry *curr = AttrCacheTable::attrCache[relId];
        while (curr != nullptr)
        {
            AttrCacheEntry *next = curr->next;

            if (curr->dirty == true)
            {
                Attribute attrCatRecord[ATTRCAT_NO_ATTRS];
                AttrCacheTable::attrCatEntryToRecord(
                    &(curr->attrCatEntry), attrCatRecord);

                RecBuffer attrCatBlock(curr->recId.block);
                attrCatBlock.setRecord(attrCatRecord, curr->recId.slot);
            }

            free(curr);
            curr = next;
        }
        AttrCacheTable::attrCache[relId] = nullptr;
    }
}

/*
 Returns relId if open, else E_RELNOTOPEN
*/
int OpenRelTable::getRelId(char relName[ATTR_SIZE]) {

  for (int i = 0; i < MAX_OPEN; i++) {
    if (RelCacheTable::relCache[i] &&
        strcmp(RelCacheTable::relCache[i]->relCatEntry.relName,
               relName) == 0) {
      return i;
    }
  }
  return E_RELNOTOPEN;
}

/*
 Opens any relation dynamically
*/
int OpenRelTable::openRel(char relName[ATTR_SIZE]) {

  // If relation already open → return relId
  int existing = getRelId(relName);
  if (existing >= 0)
    return existing;

  // Find free slot in open relation table (skip 0 and 1)
  int relId = -1;
  for (int i = 2; i < MAX_OPEN; i++) {
    if (RelCacheTable::relCache[i] == nullptr) {
      relId = i;
      break;
    }
  }

  if (relId == -1)
    return E_CACHEFULL;

  /* ---------- Search RELATIONCAT ---------- */

  RecBuffer relBuf(RELCAT_BLOCK);

  HeadInfo h;
  relBuf.getHeader(&h);

  unsigned char slotmap[h.numSlots];
  relBuf.getSlotMap(slotmap);

  RelCacheEntry temp;
  bool found = false;

  for (int i = 0; i < h.numSlots; i++) {

    if (slotmap[i] == SLOT_UNOCCUPIED)
      continue;

    Attribute rec[RELCAT_NO_ATTRS];
    relBuf.getRecord(rec, i);
    
    //my modification
    RelCacheTable::recordToRelCatEntry(rec, &temp.relCatEntry);
    printf("%s %d\n",temp.relCatEntry.relName,(temp.relCatEntry.numRecs)*1.0/(2048*0.1));
    if (strcmp(rec[RELCAT_REL_NAME_INDEX].sVal, relName) == 0) {

      RelCacheTable::recordToRelCatEntry(rec, &temp.relCatEntry);

      temp.recId.block = RELCAT_BLOCK;
      temp.recId.slot  = i;

      found = true;
      break;
    }
  }

  if (!found)
    return E_RELNOTEXIST;

  /* ---------- Insert into Relation Cache ---------- */

  RelCacheTable::relCache[relId] =
      (RelCacheEntry *)malloc(sizeof(RelCacheEntry));

  if (!RelCacheTable::relCache[relId])
    return E_CACHEFULL;

  *(RelCacheTable::relCache[relId]) = temp;

  RelCacheTable::relCache[relId]->dirty = false;
  RelCacheTable::relCache[relId]->searchIndex = {-1, -1};

  /* ---------- Load Attribute Cache ---------- */

  AttrCacheEntry *head = nullptr;
  AttrCacheEntry *prev = nullptr;

  int block = ATTRCAT_BLOCK;

  while (block != -1) {

    RecBuffer buf(block);
    buf.getHeader(&h);

    unsigned char attrSlotmap[h.numSlots];
    buf.getSlotMap(attrSlotmap);

    for (int i = 0; i < h.numSlots; i++) {

      if (attrSlotmap[i] == SLOT_UNOCCUPIED)
        continue;

      Attribute rec[ATTRCAT_NO_ATTRS];
      buf.getRecord(rec, i);

      if (strcmp(rec[ATTRCAT_REL_NAME_INDEX].sVal, relName) == 0) {

        AttrCacheEntry *e =
            (AttrCacheEntry *)malloc(sizeof(AttrCacheEntry));

        if (!e)
          continue;

        AttrCacheTable::recordToAttrCatEntry(rec, &e->attrCatEntry);

        e->recId.block = block;
        e->recId.slot  = i;
        // *** BUG FIX: dirty and searchIndex were never initialized here
        e->dirty = false;
        e->searchIndex = {-1, -1};
        e->next = nullptr;

        if (!head)
          head = e;
        else
          prev->next = e;

        prev = e;
      }
    }

    block = h.rblock;
  }

  AttrCacheTable::attrCache[relId] = head;

  // *** BUG FIX: Mark this slot as occupied in tableMetaInfo
  tableMetaInfo[relId].free = false;
  strcpy(tableMetaInfo[relId].relName, relName);

  return relId;
}

/*
 Closes relation
*/
int OpenRelTable::closeRel(int relId) {

  if (relId == RELCAT_RELID || relId == ATTRCAT_RELID)
    return E_NOTPERMITTED;

  if (relId < 0 || relId >= MAX_OPEN)
    return E_OUTOFBOUND;

  if (!RelCacheTable::relCache[relId])
    return E_RELNOTOPEN;

  /****** Write back Relation Cache entry if modified ******/

  if (RelCacheTable::relCache[relId]->dirty == true) {

    RelCacheEntry *entry = RelCacheTable::relCache[relId];

    Attribute rec[RELCAT_NO_ATTRS];
    RelCacheTable::relCatEntryToRecord(&entry->relCatEntry, rec);

    RecId recId = entry->recId;

    RecBuffer relCatBlock(recId.block);
    relCatBlock.setRecord(rec, recId.slot);
  }

  /****** Free Relation Cache memory ******/

  free(RelCacheTable::relCache[relId]);
  RelCacheTable::relCache[relId] = nullptr;

  /****** Write back dirty Attribute Cache entries and free list ******/

  AttrCacheEntry *cur = AttrCacheTable::attrCache[relId];
  while (cur) {
    if (cur->dirty == true)
    {
      Attribute rec[ATTRCAT_NO_ATTRS];
      AttrCacheTable::attrCatEntryToRecord(&cur->attrCatEntry, rec);

      RecId recId = cur->recId;
      RecBuffer attrCatBlock(recId.block);
      attrCatBlock.setRecord(rec, recId.slot);
    }
    AttrCacheEntry *next = cur->next;
    free(cur);
    cur = next;
  }
  AttrCacheTable::attrCache[relId] = nullptr;

  // Mark Open Relation Table entry as free
  tableMetaInfo[relId].free = true;

  return SUCCESS;
}
