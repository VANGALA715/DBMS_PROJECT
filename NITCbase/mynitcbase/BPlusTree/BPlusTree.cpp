#include "BPlusTree.h"
#include "../Algebra/Algebra.h"
#include <cstring>

int BPlusTree::findLeafToInsert(int rootBlock, Attribute attrVal, int attrType) {
    int blockNum = rootBlock;

    while (StaticBuffer::getStaticBlockType(blockNum) != IND_LEAF) {

        IndInternal internalBlk(blockNum);
        HeadInfo header;
        internalBlk.getHeader(&header);
        int numEntries = header.numEntries;

        int i;
        for (i = 0; i < numEntries; i++) {
            InternalEntry entry;
            internalBlk.getEntry(&entry, i);

            if (compareAttrs(entry.attrVal, attrVal, attrType) >= 0) {
                blockNum = entry.lChild;
                break;
            }
        }

        // No entry >= attrVal found → go to rightmost child
        if (i == numEntries) {
            InternalEntry entry;
            internalBlk.getEntry(&entry, numEntries - 1);
            blockNum = entry.rChild;
        }
    }

    return blockNum;
}

RecId BPlusTree::bPlusSearch(int relId, char attrName[ATTR_SIZE],
                             Attribute attrVal, int op)
{
    IndexId searchIndex;
    AttrCacheTable::getSearchIndex(relId, attrName, &searchIndex);

    AttrCatEntry attrCatEntry;
    AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);

    int attrType = attrCatEntry.attrType;

    int block, index;

    if (searchIndex.block == -1 && searchIndex.index == -1) {
        // First time search
        block = attrCatEntry.rootBlock;
        index = 0;

        if (block == -1)
            return RecId{-1, -1};

    } else {
        // Continue from previous position
        block = searchIndex.block;
        index = searchIndex.index + 1;

        IndLeaf leaf(block);
        HeadInfo leafHead;
        leaf.getHeader(&leafHead);

        if (index >= leafHead.numEntries) {
            block = leafHead.rblock;
            index = 0;

            if (block == -1)
                return RecId{-1, -1};
        }
    }

    // Traverse internal nodes to reach correct leaf
    while (StaticBuffer::getStaticBlockType(block) == IND_INTERNAL) {

        IndInternal internalBlk(block);
        HeadInfo intHead;
        internalBlk.getHeader(&intHead);

        InternalEntry intEntry;

        if (op == NE || op == LT || op == LE) {
            // Go to leftmost child
            internalBlk.getEntry(&intEntry, 0);
            block = intEntry.lChild;

        } else {
            // EQ, GE, GT — find first internal entry >= attrVal
            int i = 0;
            bool found = false;

            while (i < intHead.numEntries) {
                internalBlk.getEntry(&intEntry, i);

                int cmpVal = compareAttrs(intEntry.attrVal, attrVal, attrType);

                if ((op == EQ && cmpVal >= 0) ||
                    (op == GE && cmpVal >= 0) ||
                    (op == GT && cmpVal >  0)) {
                    found = true;
                    break;
                }

                i++;
            }

            if (found)
                block = intEntry.lChild;
            else
                block = intEntry.rChild;
        }
    }

    // Now at a leaf — scan for matching entry
    while (block != -1) {

        IndLeaf leafBlk(block);
        HeadInfo leafHead;
        leafBlk.getHeader(&leafHead);

        Index leafEntry;

        while (index < leafHead.numEntries) {

            leafBlk.getEntry(&leafEntry, index);

            int cmpVal = compareAttrs(leafEntry.attrVal, attrVal, attrType);

            if ((op == EQ && cmpVal == 0) ||
                (op == LE && cmpVal <= 0) ||
                (op == LT && cmpVal <  0) ||
                (op == GT && cmpVal >  0) ||
                (op == GE && cmpVal >= 0) ||
                (op == NE && cmpVal != 0)) {

                searchIndex.block = block;
                searchIndex.index = index;
                AttrCacheTable::setSearchIndex(relId, attrName, &searchIndex);

                return RecId{leafEntry.block, leafEntry.slot};
            }

            // Past the point where a match is possible for these ops
            if ((op == EQ || op == LE || op == LT) && cmpVal > 0)
                return RecId{-1, -1};

            index++;
        }

        // For NE scan all leaves; for all others stop at this leaf
        if (op != NE)
            break;

        block = leafHead.rblock;
        index = 0;
    }

    return RecId{-1, -1};
}

int BPlusTree::bPlusCreate(int relId, char attrName[ATTR_SIZE])
{
    if (relId == RELCAT_RELID || relId == ATTRCAT_RELID)
        return E_NOTPERMITTED;

    AttrCatEntry attrCatBuf;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    // Index already exists — nothing to do
    if (attrCatBuf.rootBlock != -1)
        return SUCCESS;

    // Allocate a new leaf block as the initial root
    IndLeaf rootBlockBuf;
    int rootBlock = rootBlockBuf.getBlockNum();

    if (rootBlock == E_DISKFULL)
        return E_DISKFULL;

    // IMPORTANT: write rootBlock to cache BEFORE the insert loop
    // bPlusInsert reads rootBlock from cache — must be set first
    attrCatBuf.rootBlock = rootBlock;
    ret = AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    // Get relation metadata to traverse all record blocks
    RelCatEntry relCatEntry;
    ret = RelCacheTable::getRelCatEntry(relId, &relCatEntry);
    if (ret != SUCCESS)
        return ret;

    int block = relCatEntry.firstBlk;

    // Insert every existing record into the B+ tree
    while (block != -1) {

        RecBuffer recBuf(block);

        unsigned char slotMap[relCatEntry.numSlotsPerBlk];
        recBuf.getSlotMap(slotMap);

        for (int slot = 0; slot < relCatEntry.numSlotsPerBlk; slot++) {

            if (slotMap[slot] == SLOT_OCCUPIED) {

                Attribute record[relCatEntry.numAttrs];
                recBuf.getRecord(record, slot);

                RecId recId{block, slot};

                ret = bPlusInsert(relId, attrName,
                                  record[attrCatBuf.offset],
                                  recId);

                if (ret == E_DISKFULL)
                    return E_DISKFULL;
            }
        }

        HeadInfo header;
        recBuf.getHeader(&header);
        block = header.rblock;
    }

    return SUCCESS;
}

int BPlusTree::bPlusDestroy(int rootBlockNum) {

    if (rootBlockNum < 0 || rootBlockNum >= DISK_BLOCKS)
        return E_OUTOFBOUND;

    int type = StaticBuffer::getStaticBlockType(rootBlockNum);

    if (type == IND_LEAF) {
        IndLeaf leaf(rootBlockNum);
        leaf.releaseBlock();
        return SUCCESS;

    } else if (type == IND_INTERNAL) {
        IndInternal internalBlk(rootBlockNum);
        HeadInfo header;
        internalBlk.getHeader(&header);

        int numEntries = header.numEntries;

        for (int i = 0; i < numEntries; i++) {
            InternalEntry entry;
            internalBlk.getEntry(&entry, i);

            // For the first entry, also destroy lChild
            if (i == 0)
                bPlusDestroy(entry.lChild);

            // For every entry, destroy rChild
            bPlusDestroy(entry.rChild);
        }

        internalBlk.releaseBlock();
        return SUCCESS;

    } else {
        return E_INVALIDBLOCK;
    }
}

int BPlusTree::bPlusInsert(int relId, char attrName[ATTR_SIZE],
                           Attribute attrVal, RecId recId) {

    AttrCatEntry attrCatBuf;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    int blockNum = attrCatBuf.rootBlock;

    if (blockNum == -1)
        return E_NOINDEX;

    int leafBlkNum = findLeafToInsert(blockNum, attrVal, attrCatBuf.attrType);

    Index entry;
    entry.attrVal = attrVal;
    entry.block   = recId.block;
    entry.slot    = recId.slot;

    ret = insertIntoLeaf(relId, attrName, leafBlkNum, entry);

    if (ret == E_DISKFULL) {
        bPlusDestroy(blockNum);

        attrCatBuf.rootBlock = -1;
        AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatBuf);

        return E_DISKFULL;
    }

    return SUCCESS;
}

int BPlusTree::insertIntoLeaf(int relId, char attrName[ATTR_SIZE],
                              int blockNum, Index indexEntry) {

    AttrCatEntry attrCatBuf;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    IndLeaf leaf(blockNum);

    HeadInfo blockHeader;
    leaf.getHeader(&blockHeader);

    int n = blockHeader.numEntries;

    Index indices[n + 1];

    int i, j;
    bool inserted = false;

    // Merge existing entries + new entry in sorted order
    for (i = 0, j = 0; i < n; i++, j++) {

        Index temp;
        leaf.getEntry(&temp, i);

        if (!inserted &&
            compareAttrs(indexEntry.attrVal, temp.attrVal,
                         attrCatBuf.attrType) < 0) {
            indices[j] = indexEntry;
            inserted = true;
            j++;
        }

        indices[j] = temp;
    }

    if (!inserted)
        indices[j] = indexEntry;

    // CASE 1: No overflow
    if (n < MAX_KEYS_LEAF) {

        blockHeader.numEntries++;
        leaf.setHeader(&blockHeader);

        for (int k = 0; k < blockHeader.numEntries; k++)
            leaf.setEntry(&indices[k], k);

        return SUCCESS;
    }

    // CASE 2: Overflow — split
    int newRightBlk = splitLeaf(blockNum, indices);

    if (newRightBlk == E_DISKFULL)
        return E_DISKFULL;

    if (blockHeader.pblock != -1) {
        // Not root — push up to parent
        InternalEntry newEntry;
        newEntry.attrVal = indices[MIDDLE_INDEX_LEAF].attrVal;
        newEntry.lChild  = blockNum;
        newEntry.rChild  = newRightBlk;

        ret = insertIntoInternal(relId, attrName,
                                 blockHeader.pblock, newEntry);
        return ret;

    } else {
        // Was root — create new root
        ret = createNewRoot(relId, attrName,
                            indices[MIDDLE_INDEX_LEAF].attrVal,
                            blockNum, newRightBlk);
        return ret;
    }
}

int BPlusTree::splitLeaf(int leafBlockNum, Index indices[]) {

    IndLeaf rightBlk;
    IndLeaf leftBlk(leafBlockNum);

    int rightBlkNum = rightBlk.getBlockNum();
    int leftBlkNum  = leafBlockNum;

    if (rightBlkNum == E_DISKFULL)
        return E_DISKFULL;

    HeadInfo leftBlkHeader, rightBlkHeader;
    leftBlk.getHeader(&leftBlkHeader);
    rightBlk.getHeader(&rightBlkHeader);

    // Setup right block header
    rightBlkHeader.numEntries = (MAX_KEYS_LEAF + 1) / 2;
    rightBlkHeader.pblock     = leftBlkHeader.pblock;
    rightBlkHeader.lblock     = leftBlkNum;
    rightBlkHeader.rblock     = leftBlkHeader.rblock;
    rightBlk.setHeader(&rightBlkHeader);

    // Update old right neighbour's lblock to point to new right block
    if (leftBlkHeader.rblock != -1) {
        IndLeaf oldRightBlk(leftBlkHeader.rblock);
        HeadInfo oldRightHeader;
        oldRightBlk.getHeader(&oldRightHeader);
        oldRightHeader.lblock = rightBlkNum;
        oldRightBlk.setHeader(&oldRightHeader);
    }

    // Setup left block header
    leftBlkHeader.numEntries = (MAX_KEYS_LEAF + 1) / 2;
    leftBlkHeader.rblock     = rightBlkNum;
    leftBlk.setHeader(&leftBlkHeader);

    // Copy entries to left block
    for (int i = 0; i < leftBlkHeader.numEntries; i++)
        leftBlk.setEntry(&indices[i], i);

    // Copy entries to right block
    for (int i = 0; i < rightBlkHeader.numEntries; i++)
        rightBlk.setEntry(&indices[i + leftBlkHeader.numEntries], i);

    return rightBlkNum;
}

int BPlusTree::insertIntoInternal(int relId, char attrName[ATTR_SIZE],
                                  int intBlockNum, InternalEntry intEntry) {

    AttrCatEntry attrCatBuf;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    IndInternal intBlk(intBlockNum);

    HeadInfo blockHeader;
    intBlk.getHeader(&blockHeader);

    int n = blockHeader.numEntries;

    InternalEntry internalEntries[n + 1];

    int i, j;
    bool inserted = false;

    // Merge existing entries + new entry in sorted order
    for (i = 0, j = 0; i < n; i++, j++) {

        InternalEntry temp;
        intBlk.getEntry(&temp, i);

        if (!inserted &&
            compareAttrs(intEntry.attrVal, temp.attrVal,
                         attrCatBuf.attrType) < 0) {

            internalEntries[j] = intEntry;
            inserted = true;
            j++;

            // Entry immediately after inserted one must have its
            // lChild = intEntry.rChild to keep pointer chain correct
            internalEntries[j] = temp;
            internalEntries[j].lChild = intEntry.rChild;

            // Manually advance i and j, then let loop do i++,j++
            // to avoid double-counting: use continue
            i++;
            j++;
            continue;
        }

        internalEntries[j] = temp;
    }

    if (!inserted)
        internalEntries[j] = intEntry;

    // CASE 1: No overflow
    if (n < MAX_KEYS_INTERNAL) {

        blockHeader.numEntries++;
        intBlk.setHeader(&blockHeader);

        for (int k = 0; k < blockHeader.numEntries; k++)
            intBlk.setEntry(&internalEntries[k], k);

        return SUCCESS;
    }

    // CASE 2: Overflow — split
    int newRightBlk = splitInternal(intBlockNum, internalEntries);

    if (newRightBlk == E_DISKFULL) {
        bPlusDestroy(intEntry.rChild);
        return E_DISKFULL;
    }

    if (blockHeader.pblock != -1) {
        // Not root — push middle key up to parent
        InternalEntry newEntry;
        newEntry.attrVal = internalEntries[MIDDLE_INDEX_INTERNAL].attrVal;
        newEntry.lChild  = intBlockNum;
        newEntry.rChild  = newRightBlk;

        ret = insertIntoInternal(relId, attrName,
                                 blockHeader.pblock, newEntry);
        return ret;

    } else {
        // Was root — create new root
        ret = createNewRoot(relId, attrName,
                            internalEntries[MIDDLE_INDEX_INTERNAL].attrVal,
                            intBlockNum, newRightBlk);
        return ret;
    }
}

int BPlusTree::splitInternal(int intBlockNum,
                             InternalEntry internalEntries[]) {

    IndInternal rightBlk;
    IndInternal leftBlk(intBlockNum);

    int rightBlkNum = rightBlk.getBlockNum();
    int leftBlkNum  = intBlockNum;

    if (rightBlkNum == E_DISKFULL)
        return E_DISKFULL;

    HeadInfo leftBlkHeader, rightBlkHeader;
    leftBlk.getHeader(&leftBlkHeader);
    rightBlk.getHeader(&rightBlkHeader);

    // Right block gets the upper half (after middle)
    rightBlkHeader.numEntries = MAX_KEYS_INTERNAL / 2;
    rightBlkHeader.pblock     = leftBlkHeader.pblock;
    rightBlk.setHeader(&rightBlkHeader);

    // Left block keeps the lower half (before middle)
    leftBlkHeader.numEntries = MAX_KEYS_INTERNAL / 2;
    leftBlk.setHeader(&leftBlkHeader);

    // Copy entries to left block
    for (int i = 0; i < leftBlkHeader.numEntries; i++)
        leftBlk.setEntry(&internalEntries[i], i);

    // Copy entries to right block (skip middle — it goes up)
    int start = MIDDLE_INDEX_INTERNAL + 1;
    for (int i = 0; i < rightBlkHeader.numEntries; i++)
        rightBlk.setEntry(&internalEntries[start + i], i);

    // Update parent pointers of all children now in right block
    for (int i = 0; i < rightBlkHeader.numEntries; i++) {

        InternalEntry entry;
        rightBlk.getEntry(&entry, i);

        // Update lChild's parent
        BlockBuffer lChildBuf(entry.lChild);
        HeadInfo lHeader;
        lChildBuf.getHeader(&lHeader);
        lHeader.pblock = rightBlkNum;
        lChildBuf.setHeader(&lHeader);

        // Update rChild's parent
        BlockBuffer rChildBuf(entry.rChild);
        HeadInfo rHeader;
        rChildBuf.getHeader(&rHeader);
        rHeader.pblock = rightBlkNum;
        rChildBuf.setHeader(&rHeader);
    }

    return rightBlkNum;
}

int BPlusTree::createNewRoot(int relId, char attrName[ATTR_SIZE],
                             Attribute attrVal,
                             int lChild, int rChild) {

    AttrCatEntry attrCatBuf;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    IndInternal newRootBlk;
    int newRootBlkNum = newRootBlk.getBlockNum();

    if (newRootBlkNum == E_DISKFULL) {
        bPlusDestroy(rChild);
        return E_DISKFULL;
    }

    HeadInfo header;
    newRootBlk.getHeader(&header);
    header.numEntries = 1;
    header.pblock     = -1;
    newRootBlk.setHeader(&header);

    InternalEntry entry;
    entry.lChild  = lChild;
    entry.attrVal = attrVal;
    entry.rChild  = rChild;
    newRootBlk.setEntry(&entry, 0);

    // Update lChild's parent pointer
    BlockBuffer lBuf(lChild);
    HeadInfo lHeader;
    lBuf.getHeader(&lHeader);
    lHeader.pblock = newRootBlkNum;
    lBuf.setHeader(&lHeader);

    // Update rChild's parent pointer
    BlockBuffer rBuf(rChild);
    HeadInfo rHeader;
    rBuf.getHeader(&rHeader);
    rHeader.pblock = newRootBlkNum;
    rBuf.setHeader(&rHeader);

    // Update rootBlock in attribute cache
    attrCatBuf.rootBlock = newRootBlkNum;
    ret = AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatBuf);
    if (ret != SUCCESS)
        return ret;

    return SUCCESS;
}
// #include "BPlusTree.h"
// #include "../Algebra/Algebra.h"
// #include <cstring>

// int BPlusTree::findLeafToInsert(int rootBlock, Attribute attrVal, int attrType) {
//     int blockNum = rootBlock;
//     while (StaticBuffer::getStaticBlockType(blockNum) != IND_LEAF) 
//     {

//         //  Create internal node
//         IndInternal internalBlk(blockNum);
//         HeadInfo header;
//         internalBlk.getHeader(&header);
//         int numEntries = header.numEntries;

//         int i;
//         for(i=0; i < numEntries; i++)
//         {
//             InternalEntry entry;
//             internalBlk.getEntry(&entry, i);

//             // Find first entry with attr >= attrVal
//             if(compareAttrs(entry.attrVal, attrVal, attrType) >= 0)
//             {
//                 blockNum = entry.lChild;
//                 break;
//             }
//         }
        
//         if (i == numEntries) 
//         {
//             InternalEntry entry;
//             internalBlk.getEntry(&entry, numEntries - 1);
//             blockNum = entry.rChild;
//         } 
//     }

//     return blockNum;
// }



// RecId BPlusTree::bPlusSearch(int relId, char attrName[ATTR_SIZE],
//                              Attribute attrVal, int op) 
// {
//     IndexId searchIndex;
//     AttrCacheTable::getSearchIndex(relId, attrName, &searchIndex);

//     AttrCatEntry attrCatEntry;
//     AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatEntry);

//     int attrType = attrCatEntry.attrType;  // use this everywhere

//     int block, index;

//     if (searchIndex.block == -1 && searchIndex.index == -1) {
//         // First time search
//         block = attrCatEntry.rootBlock;
//         index = 0;

//         if (block == -1)
//             return RecId{-1, -1};

//     } else {
//         // Continue from where we left off
//         block = searchIndex.block;
//         index = searchIndex.index + 1;

//         IndLeaf leaf(block);
//         HeadInfo leafHead;
//         leaf.getHeader(&leafHead);

//         if (index >= leafHead.numEntries) {
//             block = leafHead.rblock;
//             index = 0;

//             if (block == -1)
//                 return RecId{-1, -1};
//         }
//     }

//     // Traverse internal nodes to reach the correct leaf
//     while (StaticBuffer::getStaticBlockType(block) == IND_INTERNAL) {

//         IndInternal internalBlk(block);
//         HeadInfo intHead;
//         internalBlk.getHeader(&intHead);

//         InternalEntry intEntry;

//         if (op == NE || op == LT || op == LE) {
//             // Go to leftmost child
//             internalBlk.getEntry(&intEntry, 0);
//             block = intEntry.lChild;

//         } else {
//             // EQ, GT, GE — find first entry >= attrVal
//             int i = 0;
//             bool found = false;

//             while (i < intHead.numEntries) {
//                 internalBlk.getEntry(&intEntry, i);

//                 int cmpVal = compareAttrs(intEntry.attrVal, attrVal, attrType);

//                 if ((op == EQ && cmpVal >= 0) ||
//                     (op == GE && cmpVal >= 0) ||
//                     (op == GT && cmpVal > 0)) {
//                     found = true;
//                     break;
//                 }

//                 i++;
//             }

//             if (found)
//                 block = intEntry.lChild;
//             else
//                 block = intEntry.rChild;
//         }
//     }

//     // Now at a leaf — scan for matching entry
//     while (block != -1) {

//         IndLeaf leafBlk(block);
//         HeadInfo leafHead;
//         leafBlk.getHeader(&leafHead);

//         Index leafEntry;

//         while (index < leafHead.numEntries) {

//             leafBlk.getEntry(&leafEntry, index);

//             int cmpVal = compareAttrs(leafEntry.attrVal, attrVal, attrType);

//             if ((op == EQ && cmpVal == 0) ||
//                 (op == LE && cmpVal <= 0) ||
//                 (op == LT && cmpVal < 0) ||
//                 (op == GT && cmpVal > 0) ||
//                 (op == GE && cmpVal >= 0) ||
//                 (op == NE && cmpVal != 0)) {

//                 searchIndex.block = block;
//                 searchIndex.index = index;
//                 AttrCacheTable::setSearchIndex(relId, attrName, &searchIndex);

//                 return RecId{leafEntry.block, leafEntry.slot};
//             }

//             // Early exit: we've gone past where a match could be
//             if ((op == EQ || op == LE || op == LT) && cmpVal > 0)
//                 return RecId{-1, -1};

//             index++;
//         }

//         // For NE we need to scan all leaves; for others stop here
//         if (op != NE)
//             break;

//         block = leafHead.rblock;
//         index = 0;
//     }

//     return RecId{-1, -1};
// }




// int BPlusTree::bPlusCreate(int relId, char attrName[ATTR_SIZE]) 
// {
//     if (relId == RELCAT_RELID || relId == ATTRCAT_RELID)
//         return E_NOTPERMITTED;

//     AttrCatEntry attrCatBuf;
//     int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     // Index already exists — nothing to do
//     if (attrCatBuf.rootBlock != -1)
//         return SUCCESS;

//     // Allocate a new leaf block to serve as the initial root
//     IndLeaf rootBlockBuf;
//     int rootBlock = rootBlockBuf.getBlockNum();

//     if (rootBlock == E_DISKFULL)
//         return E_DISKFULL;

//     // Write rootBlock into the attribute cache BEFORE inserting any records
//     // bPlusInsert reads rootBlock from cache — it must be set first
//     attrCatBuf.rootBlock = rootBlock;
//     ret = AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     // Get relation metadata to traverse all record blocks
//     RelCatEntry relCatEntry;
//     ret = RelCacheTable::getRelCatEntry(relId, &relCatEntry);
//     if (ret != SUCCESS)
//         return ret;

//     int block = relCatEntry.firstBlk;

//     // Insert every existing record into the B+ tree
//     while (block != -1) {

//         RecBuffer recBuf(block);

//         unsigned char slotMap[relCatEntry.numSlotsPerBlk];
//         recBuf.getSlotMap(slotMap);

//         for (int slot = 0; slot < relCatEntry.numSlotsPerBlk; slot++) {

//             if (slotMap[slot] == SLOT_OCCUPIED) {

//                 Attribute record[relCatEntry.numAttrs];
//                 recBuf.getRecord(record, slot);

//                 RecId recId{block, slot};

//                 ret = bPlusInsert(relId, attrName,
//                                   record[attrCatBuf.offset],
//                                   recId);

//                 if (ret == E_DISKFULL)
//                     return E_DISKFULL;
//             }
//         }

//         HeadInfo header;
//         recBuf.getHeader(&header);
//         block = header.rblock;
//     }

//     return SUCCESS;
// }





// int BPlusTree::bPlusDestroy(int rootBlockNum) {
//     if (rootBlockNum < 0 || rootBlockNum >= DISK_BLOCKS) 
//     {
//         return E_OUTOFBOUND;
//     }
//     // Get Block Type
//     int type = StaticBuffer::getStaticBlockType(rootBlockNum);

//     if (type == IND_LEAF) 
//     {
//         // declare an instance of IndLeaf for rootBlockNum using appropriate
//         // constructor
//          IndLeaf leaf(rootBlockNum);
//         // release the block using BlockBuffer::releaseBlock().
//          leaf.releaseBlock();
        
//         return SUCCESS;

//     } else if (type == IND_INTERNAL) {
//         // declare an instance of IndInternal for rootBlockNum using appropriate
//         // constructor
//         IndInternal internalBlk(rootBlockNum);
//         // load the header of the block using BlockBuffer::getHeader().
//         HeadInfo header;
//         internalBlk.getHeader(&header);

//         int numEntries = header.numEntries;
//         for(int i=0; i < numEntries; i++)
//         {
//             InternalEntry entry;
//             internalBlk.getEntry(&entry, i);

//             // for first entry ->  destroy LChild
//             if(i==0)
//             bPlusDestroy(entry.lChild);

//             // For all entries -> destroy rChild
//             bPlusDestroy(entry.rChild);
//         }
//          internalBlk.releaseBlock();
//         // release the block using BlockBuffer::releaseBlock().

//         return SUCCESS;

//     } else {
//         // (block is not an index block.)
//         return E_INVALIDBLOCK;
//     }
// }
// int BPlusTree::bPlusInsert(int relId, char attrName[ATTR_SIZE],
//                            Attribute attrVal, RecId recId) {

//     // Get attribute entry
//     AttrCatEntry attrCatBuf;
//     int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     int blockNum = attrCatBuf.rootBlock;

//     // No index exists
//     if (blockNum == -1)
//         return E_NOINDEX;

//     // Find leaf block
//     int leafBlkNum = findLeafToInsert(blockNum,
//                                       attrVal,
//                                       attrCatBuf.attrType);

//     // Prepare index entry
//     Index entry;
//     entry.attrVal = attrVal;
//     entry.block = recId.block;
//     entry.slot = recId.slot;

//     // Insert into leaf
//     ret = insertIntoLeaf(relId, attrName, leafBlkNum, entry);

//     // If disk full → destroy tree
//     if (ret == E_DISKFULL) {

//         // Destroy entire B+ tree
//         bPlusDestroy(blockNum);

//         // Update rootBlock = -1
//         attrCatBuf.rootBlock = -1;

//         AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatBuf);

//         return E_DISKFULL;
//     }

//     return SUCCESS;
// }
// int BPlusTree::insertIntoLeaf(int relId, char attrName[ATTR_SIZE],
//                               int blockNum, Index indexEntry) {

//     // Get attribute entry
//     AttrCatEntry attrCatBuf;
//     int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     // Leaf block
//     IndLeaf leaf(blockNum);

//     // Get header
//     HeadInfo blockHeader;
//     leaf.getHeader(&blockHeader);

//     int n = blockHeader.numEntries;

//     // Temporary array (existing + new)
//     Index indices[n + 1];

//     int i, j;
//     bool inserted = false;

//     // Merge old entries + new entry in sorted order
//     for (i = 0, j = 0; i < n; i++, j++) {

//         Index temp;
//         leaf.getEntry(&temp, i);

//         if (!inserted &&
//             compareAttrs(indexEntry.attrVal, temp.attrVal,
//                          attrCatBuf.attrType) < 0) {

//             indices[j] = indexEntry;
//             inserted = true;
//             j++;
//         }

//         indices[j] = temp;
//     }

//     if (!inserted) {
//         indices[j] = indexEntry;
//     }

//     // CASE 1: No overflow
//     if (n != MAX_KEYS_LEAF) {

//         blockHeader.numEntries++;

//         leaf.setHeader(&blockHeader);

//         for (int k = 0; k < blockHeader.numEntries; k++) {
//             leaf.setEntry(&indices[k], k);
//         }

//         return SUCCESS;
//     }

//     // CASE 2: Overflow → split
//     int newRightBlk = splitLeaf(blockNum, indices);

//     if (newRightBlk == E_DISKFULL)
//         return E_DISKFULL;

//     // If NOT root
//     if (blockHeader.pblock != -1) {

//         InternalEntry newEntry;
//         newEntry.attrVal = indices[MIDDLE_INDEX_LEAF].attrVal;
//         newEntry.lChild = blockNum;
//         newEntry.rChild = newRightBlk;

//         ret = insertIntoInternal(relId, attrName,
//                                  blockHeader.pblock, newEntry);

//         return ret;
//     }
//     else {
//         // Root split
//         ret = createNewRoot(relId, attrName,
//                             indices[MIDDLE_INDEX_LEAF].attrVal,
//                             blockNum, newRightBlk);

//         return ret;
//     }
// }






// int BPlusTree::splitLeaf(int leafBlockNum, Index indices[]) {

//     // Create new right block
//     IndLeaf rightBlk;

//     // Read existing (left) block
//     IndLeaf leftBlk(leafBlockNum);

//     int rightBlkNum = rightBlk.getBlockNum();
//     int leftBlkNum = leafBlockNum;

//     // Disk full check
//     if (rightBlkNum == E_DISKFULL) {
//         return E_DISKFULL;
//     }

//     HeadInfo leftBlkHeader, rightBlkHeader;

//     // Get headers
//     leftBlk.getHeader(&leftBlkHeader);
//     rightBlk.getHeader(&rightBlkHeader);

//     // Setup right block header
//     rightBlkHeader.numEntries = (MAX_KEYS_LEAF + 1) / 2;
//     rightBlkHeader.pblock = leftBlkHeader.pblock;
//     rightBlkHeader.lblock = leftBlkNum;
//     rightBlkHeader.rblock = leftBlkHeader.rblock;

//     rightBlk.setHeader(&rightBlkHeader);

//     // Setup left block header
//     leftBlkHeader.numEntries = (MAX_KEYS_LEAF + 1) / 2;
//     leftBlkHeader.rblock = rightBlkNum;

//     leftBlk.setHeader(&leftBlkHeader);

//     // Copy entries to left block
//     for (int i = 0; i < leftBlkHeader.numEntries; i++) {
//         leftBlk.setEntry(&indices[i], i);
//     }

//     // Copy entries to right block
//     for (int i = 0; i < rightBlkHeader.numEntries; i++) {
//         rightBlk.setEntry(&indices[i + leftBlkHeader.numEntries], i);
//     }

//     return rightBlkNum;
// }




// int BPlusTree::insertIntoInternal(int relId, char attrName[ATTR_SIZE],
//                                   int intBlockNum, InternalEntry intEntry) {

//     AttrCatEntry attrCatBuf;
//     int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     IndInternal intBlk(intBlockNum);

//     HeadInfo blockHeader;
//     intBlk.getHeader(&blockHeader);

//     int n = blockHeader.numEntries;

//     InternalEntry internalEntries[n + 1];

//     int i, j;
//     bool inserted = false;

//     // Merge existing entries with the new entry in sorted order
//     for (i = 0, j = 0; i < n; i++, j++) {

//         InternalEntry temp;
//         intBlk.getEntry(&temp, i);

//         if (!inserted &&
//             compareAttrs(intEntry.attrVal, temp.attrVal, attrCatBuf.attrType) < 0) {

//             internalEntries[j] = intEntry;
//             inserted = true;
//             j++;

//             // The entry that follows the inserted one must have its
//             // lChild updated to intEntry.rChild to maintain correct pointers
//             internalEntries[j] = temp;
//             internalEntries[j].lChild = intEntry.rChild;
//             i++;
//             j++;
//         } else {
//             internalEntries[j] = temp;
//         }
//     }

//     if (!inserted) {
//         internalEntries[j] = intEntry;
//     }

//     // CASE 1: No overflow — write back directly
//     if (n < MAX_KEYS_INTERNAL) {

//         blockHeader.numEntries++;
//         intBlk.setHeader(&blockHeader);

//         for (int k = 0; k < blockHeader.numEntries; k++)
//             intBlk.setEntry(&internalEntries[k], k);

//         return SUCCESS;
//     }

//     // CASE 2: Overflow — split the internal block
//     int newRightBlk = splitInternal(intBlockNum, internalEntries);

//     if (newRightBlk == E_DISKFULL) {
//         bPlusDestroy(intEntry.rChild);
//         return E_DISKFULL;
//     }

//     if (blockHeader.pblock != -1) {
//         // Not root — push middle key up to parent
//         InternalEntry newEntry;
//         newEntry.attrVal = internalEntries[MIDDLE_INDEX_INTERNAL].attrVal;
//         newEntry.lChild  = intBlockNum;
//         newEntry.rChild  = newRightBlk;

//         ret = insertIntoInternal(relId, attrName, blockHeader.pblock, newEntry);
//         return ret;

//     } else {
//         // This block was root — create a new root
//         ret = createNewRoot(relId, attrName,
//                             internalEntries[MIDDLE_INDEX_INTERNAL].attrVal,
//                             intBlockNum, newRightBlk);
//         return ret;
//     }
// }




// int BPlusTree::splitInternal(int intBlockNum,
//                              InternalEntry internalEntries[]) {

//     // Create new right block
//     IndInternal rightBlk;

//     // Existing (left) block
//     IndInternal leftBlk(intBlockNum);

//     int rightBlkNum = rightBlk.getBlockNum();
//     int leftBlkNum = intBlockNum;

//     // Disk full check
//     if (rightBlkNum == E_DISKFULL) {
//         return E_DISKFULL;
//     }

//     HeadInfo leftBlkHeader, rightBlkHeader;

//     // Get headers
//     leftBlk.getHeader(&leftBlkHeader);
//     rightBlk.getHeader(&rightBlkHeader);

//     // Set right block header
//     rightBlkHeader.numEntries = (MAX_KEYS_INTERNAL) / 2;
//     rightBlkHeader.pblock = leftBlkHeader.pblock;

//     rightBlk.setHeader(&rightBlkHeader);

//     // Set left block header
//     leftBlkHeader.numEntries = (MAX_KEYS_INTERNAL) / 2;

//     leftBlk.setHeader(&leftBlkHeader);

//     // Copy entries to left block (0 to 49)
//     for (int i = 0; i < leftBlkHeader.numEntries; i++) {
//         leftBlk.setEntry(&internalEntries[i], i);
//     }

//     // Copy entries to right block (51 to 100)
//     int start = MIDDLE_INDEX_INTERNAL + 1;

//     for (int i = 0; i < rightBlkHeader.numEntries; i++) {
//         rightBlk.setEntry(&internalEntries[start + i], i);
//     }

//     // Update parent pointers of children in right block
//     for (int i = 0; i < rightBlkHeader.numEntries; i++) {

//         InternalEntry entry;
//         rightBlk.getEntry(&entry, i);

//         // Update lChild
//         BlockBuffer lChildBuf(entry.lChild);
//         HeadInfo lHeader;
//         lChildBuf.getHeader(&lHeader);
//         lHeader.pblock = rightBlkNum;
//         lChildBuf.setHeader(&lHeader);

//         // Update rChild
//         BlockBuffer rChildBuf(entry.rChild);
//         HeadInfo rHeader;
//         rChildBuf.getHeader(&rHeader);
//         rHeader.pblock = rightBlkNum;
//         rChildBuf.setHeader(&rHeader);
//     }

//     return rightBlkNum;
// }






// int BPlusTree::createNewRoot(int relId, char attrName[ATTR_SIZE],
//                              Attribute attrVal,
//                              int lChild, int rChild) {

//     // Get attribute entry
//     AttrCatEntry attrCatBuf;
//     int ret = AttrCacheTable::getAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     // Create new root block
//     IndInternal newRootBlk;

//     int newRootBlkNum = newRootBlk.getBlockNum();

//     if (newRootBlkNum == E_DISKFULL) {
//         // destroy subtree built so far
//         bPlusDestroy(rChild);
//         return E_DISKFULL;
//     }

//     // Set header
//     HeadInfo header;
//     newRootBlk.getHeader(&header);

//     header.numEntries = 1;
//     header.pblock = -1;   // root has no parent

//     newRootBlk.setHeader(&header);

//     // Set first entry
//     InternalEntry entry;
//     entry.lChild = lChild;
//     entry.attrVal = attrVal;
//     entry.rChild = rChild;

//     newRootBlk.setEntry(&entry, 0);

//     // Update left child parent
//     BlockBuffer lBuf(lChild);
//     HeadInfo lHeader;
//     lBuf.getHeader(&lHeader);
//     lHeader.pblock = newRootBlkNum;
//     lBuf.setHeader(&lHeader);

//     // Update right child parent
//     BlockBuffer rBuf(rChild);
//     HeadInfo rHeader;
//     rBuf.getHeader(&rHeader);
//     rHeader.pblock = newRootBlkNum;
//     rBuf.setHeader(&rHeader);

//     // Update rootBlock in attribute entry
//     attrCatBuf.rootBlock = newRootBlkNum;

//     ret = AttrCacheTable::setAttrCatEntry(relId, attrName, &attrCatBuf);
//     if (ret != SUCCESS)
//         return ret;

//     return SUCCESS;
// }