#include "Schema.h"
#include <cmath>
#include <cstring>
int Schema::openRel(char relName[ATTR_SIZE]) {
  int ret = OpenRelTable::openRel(relName);
  if(ret >= 0){
    return SUCCESS;
  }
  return ret;
}
int Schema::closeRel(char relName[ATTR_SIZE]) {
  if (strcmp(relName,RELCAT_RELNAME)==0||strcmp(relName,ATTRCAT_RELNAME)==0) {
    return E_NOTPERMITTED;
  }

  int relId = OpenRelTable::getRelId(relName);

  if (relId==E_RELNOTOPEN) {
    return E_RELNOTOPEN;
  }

  return OpenRelTable::closeRel(relId);
}

int Schema::renameRel(char oldRelName[ATTR_SIZE], char newRelName[ATTR_SIZE]) {

    // If old or new name is RELATIONCAT or ATTRIBUTECAT → not permitted
    if (strcmp(oldRelName, RELCAT_RELNAME) == 0 ||
        strcmp(oldRelName, ATTRCAT_RELNAME) == 0 ||
        strcmp(newRelName, RELCAT_RELNAME) == 0 ||
        strcmp(newRelName, ATTRCAT_RELNAME) == 0) {
        return E_NOTPERMITTED;
    }

    // If the relation is open -> return E_RELOPEN
    // getRelId returns E_RELNOTOPEN if relation is NOT open
    if (OpenRelTable::getRelId(oldRelName) != E_RELNOTOPEN) {
        return E_RELOPEN;
    }

    // Rename relation
    int retVal = BlockAccess::renameRelation(oldRelName, newRelName);
    return retVal;
}
int Schema::renameAttr(char *relName, char *oldAttrName, char *newAttrName) {

    // If relName is RELATIONCAT or ATTRIBUTECAT -> not permitted
    if (strcmp(relName, RELCAT_RELNAME) == 0 ||
        strcmp(relName, ATTRCAT_RELNAME) == 0) {
        return E_NOTPERMITTED;
    }

    // If the relation is open → return E_RELOPEN
    // getRelId returns E_RELNOTOPEN if relation is NOT open
    if (OpenRelTable::getRelId(relName) != E_RELNOTOPEN) {
        return E_RELOPEN;
    }

    // Rename attribute
    int retVal = BlockAccess::renameAttribute(relName, oldAttrName, newAttrName);
    return retVal;
}
int Schema::createRel(char relName[],int nAttrs, char attrs[][ATTR_SIZE],int attrtype[]){

    Attribute relNameAsAttribute;
    strcpy(relNameAsAttribute.sVal,relName); 

    RecId targetRelId;

    RelCacheTable::resetSearchIndex(RELCAT_RELID);

    targetRelId = BlockAccess::linearSearch(
        RELCAT_RELID,
        (char *)RELCAT_ATTR_RELNAME,
        relNameAsAttribute,
        EQ
    );

    if(targetRelId.block != -1)
        return E_RELEXIST;

    /* -------- CHECK DUPLICATES --------- */

    for(int i=0; i<nAttrs; i++)
    {
        for(int j=i+1; j<nAttrs; j++)
        {
            if(strcmp(attrs[i],attrs[j]) == 0)
                return E_DUPLICATEATTR;
        }
    }

    /* ----- CREATE RELATION CATALOG RECORD ----- */

    Attribute relCatRecord[RELCAT_NO_ATTRS];

    strcpy(relCatRecord[RELCAT_REL_NAME_INDEX].sVal,relName);
    relCatRecord[RELCAT_NO_ATTRIBUTES_INDEX].nVal = nAttrs;
    relCatRecord[RELCAT_NO_RECORDS_INDEX].nVal = 0;
    relCatRecord[RELCAT_FIRST_BLOCK_INDEX].nVal = -1;
    relCatRecord[RELCAT_LAST_BLOCK_INDEX].nVal = -1;
    relCatRecord[RELCAT_NO_SLOTS_PER_BLOCK_INDEX].nVal = floor(2016 / (16 * nAttrs + 1));

    int retVal = BlockAccess::insert(RELCAT_RELID , relCatRecord);

    if(retVal != SUCCESS)
        return retVal;

    /* -------- INSERT INTO ATTRIBUTE CATALOG -------- */

    for(int i=0; i<nAttrs; i++)
    {
        Attribute attrCatRecord[ATTRCAT_NO_ATTRS];

        strcpy(attrCatRecord[ATTRCAT_REL_NAME_INDEX].sVal, relName);
        strcpy(attrCatRecord[ATTRCAT_ATTR_NAME_INDEX].sVal,attrs[i]);
        attrCatRecord[ATTRCAT_ATTR_TYPE_INDEX].nVal = attrtype[i];
        attrCatRecord[ATTRCAT_PRIMARY_FLAG_INDEX].nVal = -1;
        attrCatRecord[ATTRCAT_ROOT_BLOCK_INDEX].nVal = -1;
        attrCatRecord[ATTRCAT_OFFSET_INDEX].nVal = i;

        retVal = BlockAccess::insert(ATTRCAT_RELID, attrCatRecord);

        if(retVal != SUCCESS)
        {
            Schema::deleteRel(relName);
            return E_DISKFULL;
        }
    }

    return SUCCESS;
}
int Schema::deleteRel(char *relName) {

    // If the relation is RELATIONCAT or ATTRIBUTECAT, deletion is not permitted
    if (strcmp(relName, RELCAT_RELNAME) == 0 || strcmp(relName, ATTRCAT_RELNAME) == 0) 
    {
        return E_NOTPERMITTED;
    }

    // Check whether the relation is currently open
    int relId = OpenRelTable::getRelId(relName);

    // If relation is open in OpenRelTable, it cannot be deleted
    if (relId != E_RELNOTOPEN) {
        return E_RELOPEN;
    }
    // Call deleteRelation in BlockAccess layer
    return BlockAccess::deleteRelation(relName);
    /*
       The only error expected from deleteRelation() is E_RELNOTEXIST.
       It might also return E_OUTOFBOUND internally if block buffer
       was initialized with invalid block number, but that should not
       happen if previous stages were implemented correctly.
    */
}
int Schema::createIndex(char relName[ATTR_SIZE],char attrName[ATTR_SIZE]){
        if(strcmp(relName,RELCAT_RELNAME) == 0 || 
           strcmp(relName,ATTRCAT_RELNAME) == 0)
         return E_NOTPERMITTED;
        // get rel-id 
       int relId = OpenRelTable::getRelId(relName);
    if(relId == E_RELNOTOPEN)
    return E_RELNOTOPEN;
    // create a B+ Tree
    return BPlusTree::bPlusCreate(relId, attrName);
}
int Schema::dropIndex(char *relName, char *attrName) {
    // Preevnt catalog modification
    if(strcmp(relName,RELCAT_RELNAME) == 0 || 
        strcmp(relName,ATTRCAT_RELNAME) == 0)
    return E_NOTPERMITTED;
    // Get RelId 
    int relId = OpenRelTable::getRelId(relName);
    if(relId == E_RELNOTOPEN)
    return E_RELNOTOPEN;
    // Get attribute catalog entry  
    AttrCatEntry attrEntry;
    int ret = AttrCacheTable::getAttrCatEntry(relId, attrName,&attrEntry);
    if(ret != SUCCESS)
    return E_ATTRNOTEXIST;

    int rootBlock = attrEntry.rootBlock;
    if (rootBlock == -1)/*attribute does not have an index*/
    {
        return E_NOINDEX;
    }

    // Destroy B+ Tree
    BPlusTree::bPlusDestroy(rootBlock);
    attrEntry.rootBlock = -1;
    // set rootBlock = -1 in the attribute cache entry of the attribute using
    ret = AttrCacheTable::setAttrCatEntry(relId, attrName, &attrEntry);
    if(ret != SUCCESS)
    return ret;

    return SUCCESS;
}
// #include "Schema.h"
// #include <cmath>
// #include <cstring>
// int Schema::openRel(char relName[ATTR_SIZE]) {
//   int ret = OpenRelTable::openRel(relName);
//   if(ret >= 0){
//     return SUCCESS;
//   }
//   return ret;
// }
// int Schema::closeRel(char relName[ATTR_SIZE]) {
//   if (strcmp(relName,RELCAT_RELNAME)==0||strcmp(relName,ATTRCAT_RELNAME)==0) {
//     return E_NOTPERMITTED;
//   }

//   int relId = OpenRelTable::getRelId(relName);

//   if (relId==E_RELNOTOPEN) {
//     return E_RELNOTOPEN;
//   }

//   return OpenRelTable::closeRel(relId);
// }

// int Schema::renameRel(char oldRelName[ATTR_SIZE], char newRelName[ATTR_SIZE]) {

//     // If old or new name is RELATIONCAT or ATTRIBUTECAT → not permitted
//     if (strcmp(oldRelName, RELCAT_RELNAME) == 0 ||
//         strcmp(oldRelName, ATTRCAT_RELNAME) == 0 ||
//         strcmp(newRelName, RELCAT_RELNAME) == 0 ||
//         strcmp(newRelName, ATTRCAT_RELNAME) == 0) {
//         return E_NOTPERMITTED;
//     }

//     // If the relation is open -> return E_RELOPEN
//     // getRelId returns E_RELNOTOPEN if relation is NOT open
//     if (OpenRelTable::getRelId(oldRelName) != E_RELNOTOPEN) {
//         return E_RELOPEN;
//     }

//     // Rename relation
//     int retVal = BlockAccess::renameRelation(oldRelName, newRelName);
//     return retVal;
// }
// int Schema::renameAttr(char *relName, char *oldAttrName, char *newAttrName) {

//     // If relName is RELATIONCAT or ATTRIBUTECAT -> not permitted
//     if (strcmp(relName, RELCAT_RELNAME) == 0 ||
//         strcmp(relName, ATTRCAT_RELNAME) == 0) {
//         return E_NOTPERMITTED;
//     }

//     // If the relation is open → return E_RELOPEN
//     // getRelId returns E_RELNOTOPEN if relation is NOT open
//     if (OpenRelTable::getRelId(relName) != E_RELNOTOPEN) {
//         return E_RELOPEN;
//     }

//     // Rename attribute
//     int retVal = BlockAccess::renameAttribute(relName, oldAttrName, newAttrName);
//     return retVal;
// }
// int Schema::createRel(char relName[],int nAttrs, char attrs[][ATTR_SIZE],int attrtype[]){

//     Attribute relNameAsAttribute;
//     strcpy(relNameAsAttribute.sVal,relName); 

//     RecId targetRelId;

//     RelCacheTable::resetSearchIndex(RELCAT_RELID);

//     targetRelId = BlockAccess::linearSearch(
//         RELCAT_RELID,
//         (char *)RELCAT_ATTR_RELNAME,
//         relNameAsAttribute,
//         EQ
//     );

//     if(targetRelId.block != -1)
//         return E_RELEXIST;

//     /* -------- CHECK DUPLICATES --------- */

//     for(int i=0; i<nAttrs; i++)
//     {
//         for(int j=i+1; j<nAttrs; j++)
//         {
//             if(strcmp(attrs[i],attrs[j]) == 0)
//                 return E_DUPLICATEATTR;
//         }
//     }

//     /* ----- CREATE RELATION CATALOG RECORD ----- */

//     Attribute relCatRecord[RELCAT_NO_ATTRS];

//     strcpy(relCatRecord[RELCAT_REL_NAME_INDEX].sVal,relName);
//     relCatRecord[RELCAT_NO_ATTRIBUTES_INDEX].nVal = nAttrs;
//     relCatRecord[RELCAT_NO_RECORDS_INDEX].nVal = 0;
//     relCatRecord[RELCAT_FIRST_BLOCK_INDEX].nVal = -1;
//     relCatRecord[RELCAT_LAST_BLOCK_INDEX].nVal = -1;
//     relCatRecord[RELCAT_NO_SLOTS_PER_BLOCK_INDEX].nVal = floor(2016 / (16 * nAttrs + 1));

//     int retVal = BlockAccess::insert(RELCAT_RELID , relCatRecord);

//     if(retVal != SUCCESS)
//         return retVal;

//     /* -------- INSERT INTO ATTRIBUTE CATALOG -------- */

//     for(int i=0; i<nAttrs; i++)
//     {
//         Attribute attrCatRecord[ATTRCAT_NO_ATTRS];

//         strcpy(attrCatRecord[ATTRCAT_REL_NAME_INDEX].sVal, relName);
//         strcpy(attrCatRecord[ATTRCAT_ATTR_NAME_INDEX].sVal,attrs[i]);
//         attrCatRecord[ATTRCAT_ATTR_TYPE_INDEX].nVal = attrtype[i];
//         attrCatRecord[ATTRCAT_PRIMARY_FLAG_INDEX].nVal = -1;
//         attrCatRecord[ATTRCAT_ROOT_BLOCK_INDEX].nVal = -1;
//         attrCatRecord[ATTRCAT_OFFSET_INDEX].nVal = i;

//         retVal = BlockAccess::insert(ATTRCAT_RELID, attrCatRecord);

//         if(retVal != SUCCESS)
//         {
//             Schema::deleteRel(relName);
//             return E_DISKFULL;
//         }
//     }

//     return SUCCESS;
// }
// int Schema::deleteRel(char *relName) {

//     // If the relation is RELATIONCAT or ATTRIBUTECAT, deletion is not permitted
//     if (strcmp(relName, RELCAT_RELNAME) == 0 || strcmp(relName, ATTRCAT_RELNAME) == 0) 
//     {
//         return E_NOTPERMITTED;
//     }

//     // Check whether the relation is currently open
//     int relId = OpenRelTable::getRelId(relName);

//     // If relation is open in OpenRelTable, it cannot be deleted
//     if (relId != E_RELNOTOPEN) {
//         return E_RELOPEN;
//     }
//     // Call deleteRelation in BlockAccess layer
//     return BlockAccess::deleteRelation(relName);
//     /*
//        The only error expected from deleteRelation() is E_RELNOTEXIST.
//        It might also return E_OUTOFBOUND internally if block buffer
//        was initialized with invalid block number, but that should not
//        happen if previous stages were implemented correctly.
//     */
// }