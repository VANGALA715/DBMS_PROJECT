#include "BlockAccess.h"
#include "../Cache/RelCacheTable.h"
#include "../Cache/AttrCacheTable.h"
#include "../Buffer/BlockBuffer.h"
#include "../Algebra/Algebra.h"
#include <cstring>

long long ComparisonCount=0;

// compare two Attributes, returns -1,0,1
int compareAttrs(Attribute a, Attribute b, int type) {
    ComparisonCount++;
    if (type == STRING)
        return strcmp(a.sVal, b.sVal);
    if (a.nVal < b.nVal) return -1;
    if (a.nVal > b.nVal) return 1;
    return 0;
}

RecId BlockAccess::linearSearch(int relId, char *attrName,
                                Attribute attrVal, int op) {

    RecId prevRecId;
    int ret = RelCacheTable::getSearchIndex(relId, &prevRecId);
    if (ret != SUCCESS) return RecId{-1, -1};

    int block, slot;

    if (prevRecId.block == -1 && prevRecId.slot == -1) {
        RelCatEntry relCatEntry;
        RelCacheTable::getRelCatEntry(relId, &relCatEntry);
        block = relCatEntry.firstBlk;
        slot = 0;
    } else {
        block = prevRecId.block;
        slot = prevRecId.slot + 1;
    }

    while (block != -1) {

        RecBuffer recBuf(block);
        HeadInfo head;
        recBuf.getHeader(&head);

        unsigned char slotMap[head.numSlots];
        recBuf.getSlotMap(slotMap);

        if (slot >= head.numSlots) {
            block = head.rblock;
            slot = 0;
            continue;
        }

        if (slotMap[slot] == SLOT_UNOCCUPIED) {
            slot++;
            continue;
        }

        Attribute record[head.numAttrs];
        recBuf.getRecord(record, slot);

        AttrCatEntry attrCatEntry;
        AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);

        Attribute recAttrVal = record[attrCatEntry.offset];
        int cmpVal = compareAttrs(recAttrVal, attrVal,
                                  attrCatEntry.attrType);

        if (
            (op == NE && cmpVal != 0) ||
            (op == LT && cmpVal < 0) ||
            (op == LE && cmpVal <= 0) ||
            (op == EQ && cmpVal == 0) ||
            (op == GT && cmpVal > 0) ||
            (op == GE && cmpVal >= 0)
        ) {
            RecId currRecId = {block, slot};
            RelCacheTable::setSearchIndex(relId, &currRecId);
            return currRecId;
        }

        slot++;
    }

    return RecId{-1, -1};
}


int BlockAccess::renameRelation(char oldName[ATTR_SIZE], char newName[ATTR_SIZE]) {

    RelCacheTable::resetSearchIndex(RELCAT_RELID);

    Attribute newRelAttr;
    strcpy(newRelAttr.sVal, newName);

    RecId recId = linearSearch(
        RELCAT_RELID,
        (char *)RELCAT_ATTR_RELNAME,
        newRelAttr,
        EQ
    );

    if (recId.block != -1)
        return E_RELEXIST;

    RelCacheTable::resetSearchIndex(RELCAT_RELID);

    Attribute oldRelAttr;
    strcpy(oldRelAttr.sVal, oldName);

    recId = linearSearch(
        RELCAT_RELID,
        (char *)RELCAT_ATTR_RELNAME,
        oldRelAttr,
        EQ
    );

    if (recId.block == -1)
        return E_RELNOTEXIST;

    RecBuffer relCatBuf(RELCAT_BLOCK);
    Attribute relCatRec[RELCAT_NO_ATTRS];

    relCatBuf.getRecord(relCatRec, recId.slot);
    strcpy(relCatRec[RELCAT_REL_NAME_INDEX].sVal, newName);
    relCatBuf.setRecord(relCatRec, recId.slot);

    // Update Attribute Catalog
    RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

    while (true) {
        RecId attrRecId = linearSearch(
            ATTRCAT_RELID,
            (char *)ATTRCAT_ATTR_RELNAME,
            oldRelAttr,
            EQ
        );
        if (attrRecId.block == -1)
            break;

        RecBuffer attrCatBuf(attrRecId.block);
        Attribute attrRec[ATTRCAT_NO_ATTRS];

        attrCatBuf.getRecord(attrRec, attrRecId.slot);
        strcpy(attrRec[ATTRCAT_REL_NAME_INDEX].sVal, newName);
        attrCatBuf.setRecord(attrRec, attrRecId.slot);
    }

    return SUCCESS;
}
int BlockAccess::renameAttribute(char relName[ATTR_SIZE],
                                 char oldName[ATTR_SIZE],
                                 char newName[ATTR_SIZE]) {

    /* reset relation catalog search index */
    RelCacheTable::resetSearchIndex(RELCAT_RELID);

    Attribute relNameAttr;
    strcpy(relNameAttr.sVal, relName);

    // Check if relation exists
    RecId relRecId = linearSearch(
        RELCAT_RELID,
        (char *)RELCAT_ATTR_RELNAME,
        relNameAttr,
        EQ
    );

    if (relRecId.block == -1)
        return E_RELNOTEXIST;

    /* reset attribute catalog search index */
    RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

    RecId attrToRenameRecId{-1, -1};
    Attribute attrCatRec[ATTRCAT_NO_ATTRS];

    while (true) {

        RecId recId = linearSearch(
            ATTRCAT_RELID,
            (char *)ATTRCAT_ATTR_RELNAME,
            relNameAttr,
            EQ
        );

        if (recId.block == -1)
            break;

        RecBuffer attrCatBuf(recId.block);
        attrCatBuf.getRecord(attrCatRec, recId.slot);

        // old attribute found
        if (strcmp(attrCatRec[ATTRCAT_ATTR_NAME_INDEX].sVal, oldName) == 0) {
            attrToRenameRecId = recId;
        }

        // new attribute already exists
        if (strcmp(attrCatRec[ATTRCAT_ATTR_NAME_INDEX].sVal, newName) == 0) {
            return E_ATTREXIST;
        }
    }

    if (attrToRenameRecId.block == -1)
        return E_ATTRNOTEXIST;
    // Rename attribute
    RecBuffer attrRenameBuf(attrToRenameRecId.block);
    attrRenameBuf.getRecord(attrCatRec, attrToRenameRecId.slot);

    strcpy(attrCatRec[ATTRCAT_ATTR_NAME_INDEX].sVal, newName);

    attrRenameBuf.setRecord(attrCatRec, attrToRenameRecId.slot);

    return SUCCESS;
}

int BlockAccess::insert(int relId, Attribute *record) {

    //Get relation catalog entry
    RelCatEntry relCatEntry;
    int ret = RelCacheTable::getRelCatEntry(relId, &relCatEntry);
    if (ret != SUCCESS)
        return ret;

    int blockNum = relCatEntry.firstBlk;

    RecId rec_id = {-1, -1};

    int numOfSlots = relCatEntry.numSlotsPerBlk;
    int numOfAttributes = relCatEntry.numAttrs;

    int prevBlockNum = -1;

    /******** Traverse existing record blocks ********/
    while (blockNum != -1) {

        RecBuffer recBuf(blockNum);

        HeadInfo header;
        recBuf.getHeader(&header);

        unsigned char slotMap[header.numSlots];
        recBuf.getSlotMap(slotMap);

        for (int i = 0; i < header.numSlots; i++) {
            if (slotMap[i] == SLOT_UNOCCUPIED) {
                rec_id.block = blockNum;
                rec_id.slot = i;
                break;
            }
        }

        if (rec_id.block != -1)
            break;

        prevBlockNum = blockNum;
        blockNum = header.rblock;
    }

    /******** No free slot found → allocate new block ********/
    if (rec_id.block == -1) {

        if (relId == RELCAT_RELID)
            return E_MAXRELATIONS;

        RecBuffer newBlock;  // Constructor1 → allocates new block

        int newBlockNum = newBlock.getBlockNum();
        if (newBlockNum < 0)
            return newBlockNum;  // E_DISKFULL etc.

        rec_id.block = newBlockNum;
        rec_id.slot = 0;

        // Setup header
        HeadInfo newHeader;
        newHeader.pblock = -1;
        newHeader.lblock = prevBlockNum;
        newHeader.rblock = -1;
        newHeader.numEntries = 0;
        newHeader.numAttrs = numOfAttributes;
        newHeader.numSlots = numOfSlots;

        newBlock.setHeader(&newHeader);

        // Initialize slot map
        unsigned char slotMap[numOfSlots];
        for (int i = 0; i < numOfSlots; i++)
            slotMap[i] = SLOT_UNOCCUPIED;

        newBlock.setSlotMap(slotMap);

        // Link previous block
        if (prevBlockNum != -1) {

            RecBuffer prevBuf(prevBlockNum);
            HeadInfo prevHeader;
            prevBuf.getHeader(&prevHeader);

            prevHeader.rblock = newBlockNum;
            prevBuf.setHeader(&prevHeader);
        }
        else {
            // First block insertion
            relCatEntry.firstBlk = newBlockNum;
        }

        relCatEntry.lastBlk = newBlockNum;

        RelCacheTable::setRelCatEntry(relId, &relCatEntry);
    }

    /******** Insert record ********/
    RecBuffer insertBuf(rec_id.block);
    insertBuf.setRecord(record, rec_id.slot);

    // Update slot map
    unsigned char slotMap[numOfSlots];
    insertBuf.getSlotMap(slotMap);
    slotMap[rec_id.slot] = SLOT_OCCUPIED;
    insertBuf.setSlotMap(slotMap);

    // Update block header numEntries
    HeadInfo header;
    insertBuf.getHeader(&header);
    header.numEntries++;
    insertBuf.setHeader(&header);

    // Update relation catalog entry record count
    relCatEntry.numRecs++;
    RelCacheTable::setRelCatEntry(relId, &relCatEntry);

    int flag = SUCCESS;

// Iterate over all attributes
for (int attrOffset = 0; attrOffset < numOfAttributes; attrOffset++) {

    AttrCatEntry attrCatEntry;

    ret = AttrCacheTable::getAttrCatEntry(relId, attrOffset, &attrCatEntry);
    if (ret != SUCCESS)
        continue;

    int rootBlock = attrCatEntry.rootBlock;

    // If index exists
    if (rootBlock != -1) {

        int retVal = BPlusTree::bPlusInsert(
            relId,
            attrCatEntry.attrName,
            record[attrOffset],
            rec_id
        );

        if (retVal == E_DISKFULL) {
            // Index destroyed due to failure
            flag = E_INDEX_BLOCKS_RELEASED;
        }
    }
}

return flag;
}
int BlockAccess::deleteRelation(char relName[ATTR_SIZE]) {

    // Prevent deleting catalogs
    if (strcmp(relName, RELCAT_RELNAME) == 0 ||
        strcmp(relName, ATTRCAT_RELNAME) == 0)
        return E_NOTPERMITTED;

    // Reset search index of relcat
    RelCacheTable::resetSearchIndex(RELCAT_RELID);

    Attribute relNameAttr;
    strcpy(relNameAttr.sVal, relName);

    // Search relation in relcat
    RecId relRecId = BlockAccess::linearSearch(
    RELCAT_RELID,
    (char*)RELCAT_ATTR_RELNAME,
    relNameAttr,
    EQ
    );


    if (relRecId.block == -1)
        return E_RELNOTEXIST;

    // Get relation catalog record
    RecBuffer relBuf(relRecId.block);
    Attribute relCatEntryRecord[RELCAT_NO_ATTRS];
    relBuf.getRecord(relCatEntryRecord, relRecId.slot);

    int firstBlock = relCatEntryRecord[RELCAT_FIRST_BLOCK_INDEX].nVal;
   
    /******** Delete all record blocks ********/
    int block = firstBlock;

    while (block != -1) {
        RecBuffer buf(block);

        HeadInfo header;
        buf.getHeader(&header);

        int nextBlock = header.rblock;

        buf.releaseBlock();

        block = nextBlock;
    }

    /******** Delete attribute catalog entries ********/
    RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

    int numberOfAttributesDeleted = 0;
     while (true) {

    // 1. Find next attribute entry
    RecId attrCatRecId = BlockAccess::linearSearch(
        ATTRCAT_RELID,
        (char*)ATTRCAT_ATTR_RELNAME,
        relNameAttr,
        EQ
    );

    // 2. Stop if no more
    if (attrCatRecId.block == -1)
        break;

    numberOfAttributesDeleted++;

    // 3. Access block
    RecBuffer attrBuf(attrCatRecId.block);

    HeadInfo header;
    attrBuf.getHeader(&header);

    // 4. Get record
    Attribute attrRecord[ATTRCAT_NO_ATTRS];
    attrBuf.getRecord(attrRecord, attrCatRecId.slot);

    // 5. Get rootBlock (for index deletion)
    int rootBlock = attrRecord[ATTRCAT_ROOT_BLOCK_INDEX].nVal;
     

    // Delete index if exists
        if (rootBlock != -1) {
            BPlusTree::bPlusDestroy(rootBlock);
        }
        
    // 6. Update slot map
    unsigned char slotMap[header.numSlots];
    attrBuf.getSlotMap(slotMap);
    slotMap[attrCatRecId.slot] = SLOT_UNOCCUPIED;
    attrBuf.setSlotMap(slotMap);

    // 7. Decrement number of entries
    header.numEntries--;
    attrBuf.setHeader(&header);

    // 8. If block becomes empty → remove block from linked list
    if (header.numEntries == 0) {

        int lblock = header.lblock;
        int rblock = header.rblock;

        // Fix left block
        if (lblock != -1) {
            RecBuffer lBuf(lblock);
            HeadInfo lHeader;
            lBuf.getHeader(&lHeader);
            lHeader.rblock = rblock;
            lBuf.setHeader(&lHeader);
        }

        // Fix right block
        if (rblock != -1) {
            RecBuffer rBuf(rblock);
            HeadInfo rHeader;
            rBuf.getHeader(&rHeader);
            rHeader.lblock = lblock;
            rBuf.setHeader(&rHeader);
        }
        else {
            // LAST BLOCK CASE
            RelCatEntry attrCatRel;
            RelCacheTable::getRelCatEntry(ATTRCAT_RELID, &attrCatRel);
            attrCatRel.lastBlk = lblock;
            RelCacheTable::setRelCatEntry(ATTRCAT_RELID, &attrCatRel);
        }

        // Delete block
        attrBuf.releaseBlock();
    }
}
    /******** Delete relation catalog entry ********/

    HeadInfo relHeader;
    relBuf.getHeader(&relHeader);

    // Update slot map
    unsigned char relSlotMap[relHeader.numSlots];
    relBuf.getSlotMap(relSlotMap);
    relSlotMap[relRecId.slot] = SLOT_UNOCCUPIED;
    relBuf.setSlotMap(relSlotMap);

    // Decrement entries
    relHeader.numEntries--;
    relBuf.setHeader(&relHeader);

    /******** Update metadata ********/

    // Update RELCAT
    RelCatEntry relCatEntry;
    RelCacheTable::getRelCatEntry(RELCAT_RELID, &relCatEntry);
    relCatEntry.numRecs--;
    RelCacheTable::setRelCatEntry(RELCAT_RELID, &relCatEntry);

    // Update ATTRCAT
    RelCatEntry attrCatEntry;
    RelCacheTable::getRelCatEntry(ATTRCAT_RELID, &attrCatEntry);
    attrCatEntry.numRecs -= numberOfAttributesDeleted;
    RelCacheTable::setRelCatEntry(ATTRCAT_RELID, &attrCatEntry);

    return SUCCESS;
}
/*int BlockAccess::search(int relId,
                        Attribute *record,
                        char attrName[ATTR_SIZE],
                        Attribute attrVal,
                        int op)
{
    // Step 1: Perform linear search
    RecId recId = BlockAccess::linearSearch(relId,
                                            attrName,
                                            attrVal,
                                            op);

    // Step 2: If not found
    if (recId.block == -1 && recId.slot == -1)
    {
        return E_NOTFOUND;
    }

    // Step 3: Fetch record from disk
    RecBuffer recBlock(recId.block);
    int retVal = recBlock.getRecord(record, recId.slot);

    if (retVal != SUCCESS)
        return retVal;

    return SUCCESS;
}*/

int BlockAccess::search(int relId,
                        Attribute *record,
                        char attrName[ATTR_SIZE],
                        Attribute attrVal,
                        int op)
{
    RecId recId;

    //Step 1: Get attribute catalog entry
    AttrCatEntry attrCatEntry;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);

    if (ret != SUCCESS)
        return ret;

    //Step 2: Check if index exists
    int rootBlock = attrCatEntry.rootBlock;

    if (rootBlock == -1)
    {
        //No index → linear search
        recId = BlockAccess::linearSearch(relId, attrName, attrVal, op);
    }
    else
    {
        //Index exists → B+ tree search
        recId = BPlusTree::bPlusSearch(relId, attrName, attrVal, op);
    }

    //Step 3: If not found
    if (recId.block == -1 && recId.slot == -1)
        return E_NOTFOUND;

    //Step 4: Fetch actual record
    RecBuffer recBuf(recId.block);
    int status = recBuf.getRecord(record, recId.slot);

    if (status != SUCCESS)
        return status;

    return SUCCESS;
}
// int BlockAccess::deleteRelation(char relName[ATTR_SIZE]) {

//     // Prevent deleting catalogs
//     if (strcmp(relName, RELCAT_RELNAME) == 0 ||
//         strcmp(relName, ATTRCAT_RELNAME) == 0)
//         return E_NOTPERMITTED;

//     // Reset RELCAT search index
//     RelCacheTable::resetSearchIndex(RELCAT_RELID);

//     Attribute relNameAttr;
//     strcpy(relNameAttr.sVal, relName);

//     // Search relation
//     RecId relRecId = BlockAccess::linearSearch(
//         RELCAT_RELID,
//         (char*)RELCAT_ATTR_RELNAME,
//         relNameAttr,
//         EQ
//     );

//     if (relRecId.block == -1)
//         return E_RELNOTEXIST;

//     RecBuffer relBuf(relRecId.block);

//     Attribute relRec[RELCAT_NO_ATTRS];
//     relBuf.getRecord(relRec, relRecId.slot);

//     int firstBlock = relRec[RELCAT_FIRST_BLOCK_INDEX].nVal;

//     /******** DELETE RECORD BLOCKS ********/
//     int block = firstBlock;

//     while (block != -1) {
//         RecBuffer buf(block);

//         HeadInfo header;
//         buf.getHeader(&header);

//         int nextBlock = header.rblock;

//         buf.releaseBlock();
//         block = nextBlock;
//     }

//     /******** DELETE ATTRCAT ENTRIES ********/
//     RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

//     int numberOfAttributesDeleted = 0;

//     while (true) {

//         RecId attrCatRecId = BlockAccess::linearSearch(
//             ATTRCAT_RELID,
//             (char*)ATTRCAT_ATTR_RELNAME,
//             relNameAttr,
//             EQ
//         );

//         if (attrCatRecId.block == -1)
//             break;

//         numberOfAttributesDeleted++;

//         RecBuffer attrBuf(attrCatRecId.block);

//         HeadInfo header;
//         attrBuf.getHeader(&header);

//         Attribute attrRec[ATTRCAT_NO_ATTRS];
//         attrBuf.getRecord(attrRec, attrCatRecId.slot);

//         int rootBlock = attrRec[ATTRCAT_ROOT_BLOCK_INDEX].nVal;

//         // Update slot map
//         unsigned char slotMap[header.numSlots];
//         attrBuf.getSlotMap(slotMap);
//         slotMap[attrCatRecId.slot] = SLOT_UNOCCUPIED;
//         attrBuf.setSlotMap(slotMap);

//         // Update header
//         header.numEntries--;
//         attrBuf.setHeader(&header);

//         if (header.numEntries == 0) {

//             int lblock = header.lblock;
//             int rblock = header.rblock;

//             // Fix left block
//             if (lblock != -1) {
//                 RecBuffer lBuf(lblock);
//                 HeadInfo lHeader;
//                 lBuf.getHeader(&lHeader);
//                 lHeader.rblock = rblock;
//                 lBuf.setHeader(&lHeader);
//             }

//             // Fix right block
//             if (rblock != -1) {
//                 RecBuffer rBuf(rblock);
//                 HeadInfo rHeader;
//                 rBuf.getHeader(&rHeader);
//                 rHeader.lblock = lblock;
//                 rBuf.setHeader(&rHeader);
//             } 
//             else {
//                 // LAST BLOCK CASE (important)
//                 RelCatEntry attrCatRel;
//                 RelCacheTable::getRelCatEntry(ATTRCAT_RELID, &attrCatRel);
//                 attrCatRel.lastBlk = lblock;
//                 RelCacheTable::setRelCatEntry(ATTRCAT_RELID, &attrCatRel);
//             }

//             attrBuf.releaseBlock();
//         }

//         // Destroy index
//         if (rootBlock != -1) {
//             BPlusTree::bPlusDestroy(rootBlock);
//         }
//     }

//     /******** DELETE RELCAT ENTRY ********/

//     HeadInfo relHeader;
//     relBuf.getHeader(&relHeader);

//     unsigned char relSlotMap[relHeader.numSlots];
//     relBuf.getSlotMap(relSlotMap);
//     relSlotMap[relRecId.slot] = SLOT_UNOCCUPIED;
//     relBuf.setSlotMap(relSlotMap);

//     relHeader.numEntries--;
//     relBuf.setHeader(&relHeader);

//     /******** UPDATE METADATA ********/

//     // RELCAT update
//     RelCatEntry relCatEntry;
//     RelCacheTable::getRelCatEntry(RELCAT_RELID, &relCatEntry);
//     relCatEntry.numRecs--;
//     RelCacheTable::setRelCatEntry(RELCAT_RELID, &relCatEntry);

//     // ATTRCAT update
//     RelCatEntry attrCatEntry;
//     RelCacheTable::getRelCatEntry(ATTRCAT_RELID, &attrCatEntry);
//     attrCatEntry.numRecs -= numberOfAttributesDeleted;
//     RelCacheTable::setRelCatEntry(ATTRCAT_RELID, &attrCatEntry);

//     return SUCCESS;
// }
/*
NOTE: the caller is expected to allocate space for the argument `record` based
      on the size of the relation. This function will only copy the result of
      the projection onto the array pointed to by the argument.
*/
int BlockAccess::project(int relId, Attribute *record) {

    RecId prevRecId;
    RelCacheTable::getSearchIndex(relId, &prevRecId);

    int block, slot;

    if (prevRecId.block == -1 && prevRecId.slot == -1)
    {
        RelCatEntry relEntry;
        RelCacheTable::getRelCatEntry(relId, &relEntry);

        block = relEntry.firstBlk;
        slot = 0;
    }
    else
    {
        block = prevRecId.block;
        slot = prevRecId.slot + 1;
    }

    while (block != -1)
    {
        RecBuffer recBuf(block);

        HeadInfo header;
        recBuf.getHeader(&header);

        unsigned char slotMap[header.numSlots];
        recBuf.getSlotMap(slotMap);

        if (slot >= header.numSlots)
        {
            block = header.rblock;
            slot = 0;
            continue;
        }
        else if (slotMap[slot] == SLOT_UNOCCUPIED)
        {
            slot++;
            continue;
        }
        else
        {
            break;
        }
    }

    if (block == -1)
        return E_NOTFOUND;

    RecId nextRecId{block, slot};

    RelCacheTable::setSearchIndex(relId, &nextRecId);

    RecBuffer recBuf(nextRecId.block);
    recBuf.getRecord(record, nextRecId.slot);

    return SUCCESS;
}
// #include "BlockAccess.h"
// #include "../Cache/RelCacheTable.h"
// #include "../Cache/AttrCacheTable.h"
// #include "../Buffer/BlockBuffer.h"
// #include <cstring>
// #include<cstdio>
// // compare two Attributes, returns -1,0,1
// int compareAttrs(Attribute a, Attribute b, int type) {
//     if (type == STRING)
//         return strcmp(a.sVal, b.sVal);
//     if (a.nVal < b.nVal) return -1;
//     if (a.nVal > b.nVal) return 1;
//     return 0;
// }
// RecId BlockAccess::linearSearch(int relId, char *attrName,
//                                 Attribute attrVal, int op) {

//     RecId prevRecId;
//     int ret = RelCacheTable::getSearchIndex(relId, &prevRecId);
//     if (ret != SUCCESS) return RecId{-1, -1};

//     int block, slot;

//     if (prevRecId.block == -1 && prevRecId.slot == -1) {
//         RelCatEntry relCatEntry;
//         RelCacheTable::getRelCatEntry(relId, &relCatEntry);
//         block = relCatEntry.firstBlk;
//         slot = 0;
//     } else {
//         block = prevRecId.block;
//         slot = prevRecId.slot + 1;
//     }

//     while (block != -1) {

//         RecBuffer recBuf(block);
//         HeadInfo head;
//         recBuf.getHeader(&head);

//         unsigned char slotMap[head.numSlots];
//         recBuf.getSlotMap(slotMap);

//         if (slot >= head.numSlots) {
//             block = head.rblock;
//             slot = 0;
//             continue;
//         }

//         if (slotMap[slot] == SLOT_UNOCCUPIED) {
//             slot++;
//             continue;
//         }

//         Attribute record[head.numAttrs];
//         recBuf.getRecord(record, slot);

//         AttrCatEntry attrCatEntry;
//         AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);

//         Attribute recAttrVal = record[attrCatEntry.offset];
//         int cmpVal = compareAttrs(recAttrVal, attrVal,
//                                   attrCatEntry.attrType);

//         if (
//             (op == NE && cmpVal != 0) ||
//             (op == LT && cmpVal < 0) ||
//             (op == LE && cmpVal <= 0) ||
//             (op == EQ && cmpVal == 0) ||
//             (op == GT && cmpVal > 0) ||
//             (op == GE && cmpVal >= 0)
//         ) {
//             RecId currRecId = {block, slot};
//             RelCacheTable::setSearchIndex(relId, &currRecId);
//             return currRecId;
//         }

//         slot++;
//     }

//     return RecId{-1, -1};
// }


// int BlockAccess::renameRelation(char oldName[ATTR_SIZE], char newName[ATTR_SIZE]) {

//     RelCacheTable::resetSearchIndex(RELCAT_RELID);

//     Attribute newRelAttr;
//     strcpy(newRelAttr.sVal, newName);

//     RecId recId = linearSearch(
//         RELCAT_RELID,
//         (char *)RELCAT_ATTR_RELNAME,
//         newRelAttr,
//         EQ
//     );

//     if (recId.block != -1)
//         return E_RELEXIST;

//     RelCacheTable::resetSearchIndex(RELCAT_RELID);

//     Attribute oldRelAttr;
//     strcpy(oldRelAttr.sVal, oldName);

//     recId = linearSearch(
//         RELCAT_RELID,
//         (char *)RELCAT_ATTR_RELNAME,
//         oldRelAttr,
//         EQ
//     );

//     if (recId.block == -1)
//         return E_RELNOTEXIST;

//     RecBuffer relCatBuf(RELCAT_BLOCK);
//     Attribute relCatRec[RELCAT_NO_ATTRS];

//     relCatBuf.getRecord(relCatRec, recId.slot);
//     strcpy(relCatRec[RELCAT_REL_NAME_INDEX].sVal, newName);
//     relCatBuf.setRecord(relCatRec, recId.slot);

//     // Update Attribute Catalog
//     RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

//     while (true) {
//         RecId attrRecId = linearSearch(
//             ATTRCAT_RELID,
//             (char *)ATTRCAT_ATTR_RELNAME,
//             oldRelAttr,
//             EQ
//         );

//         if (attrRecId.block == -1)
//             break;

//         RecBuffer attrCatBuf(attrRecId.block);
//         Attribute attrRec[ATTRCAT_NO_ATTRS];

//         attrCatBuf.getRecord(attrRec, attrRecId.slot);
//         strcpy(attrRec[ATTRCAT_REL_NAME_INDEX].sVal, newName);
//         attrCatBuf.setRecord(attrRec, attrRecId.slot);
//     }

//     return SUCCESS;
// }
// int BlockAccess::renameAttribute(char relName[ATTR_SIZE],
//                                  char oldName[ATTR_SIZE],
//                                  char newName[ATTR_SIZE]) {

//     /* reset relation catalog search index */
//     RelCacheTable::resetSearchIndex(RELCAT_RELID);

//     Attribute relNameAttr;
//     strcpy(relNameAttr.sVal, relName);

//     // Check if relation exists
//     RecId relRecId = linearSearch(
//         RELCAT_RELID,
//         (char *)RELCAT_ATTR_RELNAME,
//         relNameAttr,
//         EQ
//     );

//     if (relRecId.block == -1)
//         return E_RELNOTEXIST;

//     /* reset attribute catalog search index */
//     RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

//     RecId attrToRenameRecId{-1, -1};
//     Attribute attrCatRec[ATTRCAT_NO_ATTRS];

//     while (true) {

//         RecId recId = linearSearch(
//             ATTRCAT_RELID,
//             (char *)ATTRCAT_ATTR_RELNAME,
//             relNameAttr,
//             EQ
//         );

//         if (recId.block == -1)
//             break;

//         RecBuffer attrCatBuf(recId.block);
//         attrCatBuf.getRecord(attrCatRec, recId.slot);

//         // old attribute found
//         if (strcmp(attrCatRec[ATTRCAT_ATTR_NAME_INDEX].sVal, oldName) == 0) {
//             attrToRenameRecId = recId;
//         }

//         // new attribute already exists
//         if (strcmp(attrCatRec[ATTRCAT_ATTR_NAME_INDEX].sVal, newName) == 0) {
//             return E_ATTREXIST;
//         }
//     }

//     if (attrToRenameRecId.block == -1)
//         return E_ATTRNOTEXIST;

//     // Rename attribute
//     RecBuffer attrRenameBuf(attrToRenameRecId.block);
//     attrRenameBuf.getRecord(attrCatRec, attrToRenameRecId.slot);

//     strcpy(attrCatRec[ATTRCAT_ATTR_NAME_INDEX].sVal, newName);

//     attrRenameBuf.setRecord(attrCatRec, attrToRenameRecId.slot);

//     return SUCCESS;
// }

// int BlockAccess::insert(int relId, Attribute *record) {

//     //Get relation catalog entry
//     RelCatEntry relCatEntry;
//     int ret = RelCacheTable::getRelCatEntry(relId, &relCatEntry);
//     if (ret != SUCCESS)
//         return ret;

//     int blockNum = relCatEntry.firstBlk;

//     RecId rec_id = {-1, -1};

//     int numOfSlots = relCatEntry.numSlotsPerBlk;
//     int numOfAttributes = relCatEntry.numAttrs;

//     int prevBlockNum = -1;

//     /******** Traverse existing record blocks ********/
//     while (blockNum != -1) {

//         RecBuffer recBuf(blockNum);

//         HeadInfo header;
//         recBuf.getHeader(&header);

//         unsigned char slotMap[header.numSlots];
//         recBuf.getSlotMap(slotMap);

//         for (int i = 0; i < header.numSlots; i++) {
//             if (slotMap[i] == SLOT_UNOCCUPIED) {
//                 rec_id.block = blockNum;
//                 rec_id.slot = i;
//                 break;
//             }
//         }

//         if (rec_id.block != -1)
//             break;

//         prevBlockNum = blockNum;
//         blockNum = header.rblock;
//     }

//     /******** No free slot found -> allocate new block ********/
//     if (rec_id.block == -1) {

//         if (relId == RELCAT_RELID)
//             return E_MAXRELATIONS;

//         RecBuffer newBlock;  // Constructor1 -> allocates new block

//         int newBlockNum = newBlock.getBlockNum();
//         if (newBlockNum < 0)
//             return newBlockNum;  // E_DISKFULL etc.

//         rec_id.block = newBlockNum;
//         rec_id.slot = 0;

//         // Setup header
//         HeadInfo newHeader;
//         newHeader.pblock = -1;
//         newHeader.lblock = prevBlockNum;
//         newHeader.rblock = -1;
//         newHeader.numEntries = 0;
//         newHeader.numAttrs = numOfAttributes;
//         newHeader.numSlots = numOfSlots;

//         newBlock.setHeader(&newHeader);

//         // Initialize slot map
//         unsigned char slotMap[numOfSlots];
//         for (int i = 0; i < numOfSlots; i++)
//             slotMap[i] = SLOT_UNOCCUPIED;

//         newBlock.setSlotMap(slotMap); 

//         // Link previous block
//         if (prevBlockNum != -1) {

//             RecBuffer prevBuf(prevBlockNum);
//             HeadInfo prevHeader;
//             prevBuf.getHeader(&prevHeader);

//             prevHeader.rblock = newBlockNum;
//             prevBuf.setHeader(&prevHeader);
//         }
//         else {
//             // First block insertion
//             relCatEntry.firstBlk = newBlockNum;
//         }

//         relCatEntry.lastBlk = newBlockNum;

//         RelCacheTable::setRelCatEntry(relId, &relCatEntry);
//     }

//     /******** Insert record ********/
//     RecBuffer insertBuf(rec_id.block);
//     insertBuf.setRecord(record, rec_id.slot);

//     // Update slot map
//     unsigned char slotMap[numOfSlots];
//     insertBuf.getSlotMap(slotMap);
//     slotMap[rec_id.slot] = SLOT_OCCUPIED;
//     insertBuf.setSlotMap(slotMap);

//     // Update block header numEntries
//     HeadInfo header;
//     insertBuf.getHeader(&header);
//     header.numEntries++;
//     insertBuf.setHeader(&header);

//     // Update relation catalog entry record count
//     relCatEntry.numRecs++;
//     RelCacheTable::setRelCatEntry(relId, &relCatEntry);

//     return SUCCESS;
// }
// /*
// NOTE: This function will copy the result of the search to the `record` argument.
//       The caller should ensure that space is allocated for `record` array
//       based on the number of attributes in the relation.
// */
// int BlockAccess::search(int relId, Attribute *record, char attrName[ATTR_SIZE], Attribute attrVal, int op) 
// {
// RelCacheTable::resetSearchIndex(relId);
// // Stage 10
// RecId recId;

// AttrCatEntry attrCatEntry;
// int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);

// if(ret != SUCCESS)
//     return ret;

// int rootBlock = attrCatEntry.rootBlock;

// if(rootBlock == -1) {

//     recId = linearSearch(relId, attrName, attrVal, op);

// }
// else {

//     recId = BPlusTree::bPlusSearch(relId, attrName, attrVal, op);

// }

// if(recId.block == -1 && recId.slot == -1)
//     return E_NOTFOUND;

// RecBuffer recBuffer(recId.block);
// recBuffer.getRecord(record, recId.slot);

// return SUCCESS;
// }
// int BlockAccess::deleteRelation(char relName[ATTR_SIZE]) {

//     // Cannot delete system catalogs
//     if(strcmp(relName, RELCAT_RELNAME) == 0 || strcmp(relName, ATTRCAT_RELNAME) == 0)
//         return E_NOTPERMITTED;

//     // Reset search index of relation catalog
//     RelCacheTable::resetSearchIndex(RELCAT_RELID);

//     Attribute relNameAttr;
//     strcpy(relNameAttr.sVal, relName);

//     // Search relation catalog
//     RecId relRecId = linearSearch(RELCAT_RELID,
//                                   (char*)RELCAT_ATTR_RELNAME,
//                                   relNameAttr,
//                                   EQ);

//     if(relRecId.block == -1 && relRecId.slot == -1)
//         return E_RELNOTEXIST;

//     // Fetch relation catalog record
//     RecBuffer relCatBuf(relRecId.block);
//     Attribute relCatEntryRecord[RELCAT_NO_ATTRS];

//     relCatBuf.getRecord(relCatEntryRecord, relRecId.slot);

//     int firstBlock = relCatEntryRecord[RELCAT_FIRST_BLOCK_INDEX].nVal;
//     int numAttrs = relCatEntryRecord[RELCAT_NO_ATTRIBUTES_INDEX].nVal;

//     /* -------- Delete all record blocks -------- */

//     int block = firstBlock;

//     while(block != -1) {

//         BlockBuffer blkBuf(block);

//         HeadInfo header;
//         blkBuf.getHeader(&header);

//         int nextBlock = header.rblock;
//         //printf("%d\n",block);
//         blkBuf.releaseBlock();

//         block = nextBlock;
//     }
//     /* -------- Delete attribute catalog entries -------- */

//     RelCacheTable::resetSearchIndex(ATTRCAT_RELID);

//     int numberOfAttributesDeleted = 0;

//     while(true) {

//         RecId attrCatRecId = linearSearch(
//             ATTRCAT_RELID,
//             (char*)ATTRCAT_ATTR_RELNAME,
//             relNameAttr,
//             EQ
//         );

//         if(attrCatRecId.block == -1 && attrCatRecId.slot == -1)
//          break;
//         numberOfAttributesDeleted++;

//         RecBuffer attrBuf(attrCatRecId.block);

//         HeadInfo header;
//         attrBuf.getHeader(&header);

//         Attribute attrRec[ATTRCAT_NO_ATTRS];
//         attrBuf.getRecord(attrRec, attrCatRecId.slot);
        
//         unsigned char slotMap[header.numSlots];
//         attrBuf.getSlotMap(slotMap);

//         slotMap[attrCatRecId.slot] = SLOT_UNOCCUPIED;

//         attrBuf.setSlotMap(slotMap);

//         header.numEntries--;
//         attrBuf.setHeader(&header);

//         if(header.numEntries == 0) {

//             int lblock = header.lblock;
//             int rblock = header.rblock;

//             if(lblock != -1) {

//                 RecBuffer leftBuf(lblock);
//                 HeadInfo leftHeader;

//                 leftBuf.getHeader(&leftHeader);
//                 leftHeader.rblock = rblock;
//                 leftBuf.setHeader(&leftHeader);
//             }

//             if(rblock != -1)
//             {

//                 RecBuffer rightBuf(rblock);
//                 HeadInfo rightHeader;

//                 rightBuf.getHeader(&rightHeader);
//                 rightHeader.lblock = lblock;
//                 rightBuf.setHeader(&rightHeader);
//             }

//             attrBuf.releaseBlock();
//         }
//     }
//     /* -------- Delete relation catalog entry -------- */

//     HeadInfo relHeader;
//     relCatBuf.getHeader(&relHeader);

//     relHeader.numEntries--;
//     relCatBuf.setHeader(&relHeader);

//     unsigned char slotMap[relHeader.numSlots];
//     relCatBuf.getSlotMap(slotMap);

//     slotMap[relRecId.slot] = SLOT_UNOCCUPIED;

//     relCatBuf.setSlotMap(slotMap);

//     /* -------- Update relation cache -------- */

//     RelCatEntry relcat;
//     RelCacheTable::getRelCatEntry(RELCAT_RELID, &relcat);

//     relcat.numRecs--;

//     RelCacheTable::setRelCatEntry(RELCAT_RELID, &relcat);

//     RelCatEntry attrcat;
//     RelCacheTable::getRelCatEntry(ATTRCAT_RELID, &attrcat);

//     attrcat.numRecs -= numberOfAttributesDeleted;

//     RelCacheTable::setRelCatEntry(ATTRCAT_RELID, &attrcat);

//     return SUCCESS;
// }
// /*
// NOTE: the caller is expected to allocate space for the argument `record` based
//       on the size of the relation. This function will only copy the result of
//       the projection onto the array pointed to by the argument.
// */
// int BlockAccess::project(int relId, Attribute *record) {

//     RecId prevRecId;
//     RelCacheTable::getSearchIndex(relId, &prevRecId);

//     int block, slot;

//     if (prevRecId.block == -1 && prevRecId.slot == -1)
//     {
//         // (new project operation. start from beginning)
//         RelCatEntry relEntry;
//         RelCacheTable::getRelCatEntry(relId, &relEntry);

//         block = relEntry.firstBlk;
//         slot = 0;
//     }
//     else
//     {
//         // (search already in progress)
//         block = prevRecId.block;
//         slot = prevRecId.slot + 1;
//     }

//     while (block != -1)
//     {
//         RecBuffer recBuf(block);

//         HeadInfo head;
//         recBuf.getHeader(&head);

//         unsigned char slotMap[head.numSlots];
//         recBuf.getSlotMap(slotMap);

//         if (slot >= head.numSlots)
//         {
//             block = head.rblock;
//             slot = 0;
//         }
//         else if (slotMap[slot] == SLOT_UNOCCUPIED)
//         {
//             slot++;
//         }
//         else
//         {
//             break;
//         }
//     }

//     if (block == -1)
//     {
//         return E_NOTFOUND;
//     }

//     RecId nextRecId{block, slot};

//     RelCacheTable::setSearchIndex(relId, &nextRecId);

//     RecBuffer recBuf(block);
//     recBuf.getRecord(record, slot);

//     return SUCCESS;
// }