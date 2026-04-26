#include "Algebra.h"
#include "../Cache/RelCacheTable.h"
#include "../Cache/AttrCacheTable.h"
#include "../Cache/OpenRelTable.h"
#include "../BlockAccess/BlockAccess.h"
#include "../Buffer/BlockBuffer.h"
#include "../Schema/Schema.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>

extern long long ComparisonCount;

// Helper: checks if string can be parsed as float
static bool isNumber(char* str) {
    int len;
    float tmp;
    int r = sscanf(str, "%f %n", &tmp, &len);
    return (r == 1 && len == (int)strlen(str));
}

/* used to select all the records that satisfy a condition */
// int Algebra::select(char srcRel[ATTR_SIZE], char tgtRel[ATTR_SIZE],
//                     char attr[ATTR_SIZE], int op, char strVal[ATTR_SIZE]) {

//     // get relation id
//     int relId = OpenRelTable::getRelId(srcRel);
//     if (relId == E_RELNOTOPEN)
//         return E_RELNOTOPEN;

//     // get attribute catalog entry for the search attribute
//     AttrCatEntry searchAttr;
//     if (AttrCacheTable::getAttrCatEntry(relId, attr, &searchAttr) != SUCCESS)
//         return E_ATTRNOTEXIST;

//     // convert string value to Attribute
//     Attribute attrVal;
//     if (searchAttr.attrType == NUMBER) {
//         if (!isNumber(strVal))
//             return E_ATTRTYPEMISMATCH;
//         attrVal.nVal = atof(strVal);
//     } else {
//         strcpy(attrVal.sVal, strVal);
//     }

//     // reset search index
//     RelCacheTable::resetSearchIndex(relId);

//     // get relation catalog entry
//     RelCatEntry relCatEntry;
//     RelCacheTable::getRelCatEntry(relId, &relCatEntry);

//     /******** Print header ********/
//     printf("|");
//     for (int i = 0; i < relCatEntry.numAttrs; i++) {
//         AttrCatEntry temp;
//         AttrCacheTable::getAttrCatEntry(relId, i, &temp);  // get by index
//         printf(" %s |", temp.attrName);
//     }
//     printf("\n");

//     /******** Scan records ********/
//     while (true) {
//         RecId recId = BlockAccess::linearSearch(relId, attr, attrVal, op);

//         if (recId.block == -1 && recId.slot == -1)
//             break;

//         // get record from block
//         RecBuffer recBuf(recId.block);
//         Attribute* record = new Attribute[relCatEntry.numAttrs];
//         recBuf.getRecord(record, recId.slot);

//         // print the record
//         printf("|");
//         for (int i = 0; i < relCatEntry.numAttrs; i++) {
//             AttrCatEntry temp;
//             AttrCacheTable::getAttrCatEntry(relId, i, &temp);  // get by index

//             if (temp.attrType == NUMBER)
//                 printf(" %.0f |", record[i].nVal);  // print numbers
//             else
//                 printf(" %s |", record[i].sVal);   // print strings
//         }
//         printf("\n");

//         delete[] record;
//     }

//     return SUCCESS;
// }

int Algebra::insert(char relName[ATTR_SIZE], int nAttrs, char record[][ATTR_SIZE]) {

    //Not permitted on system catalogs
    if (strcmp(relName, RELCAT_RELNAME) == 0 ||
        strcmp(relName, ATTRCAT_RELNAME) == 0)
        return E_NOTPERMITTED;

    //Get relation ID
    int relId = OpenRelTable::getRelId(relName);
    if (relId == E_RELNOTOPEN)
        return E_RELNOTOPEN;

    //Get relation catalog entry
    RelCatEntry relCatEntry;
    int ret = RelCacheTable::getRelCatEntry(relId, &relCatEntry);
    if (ret != SUCCESS)
        return ret;

    //Check attribute count
    if (relCatEntry.numAttrs != nAttrs)
        return E_NATTRMISMATCH;

    //Prepare record values
    Attribute recordValues[relCatEntry.numAttrs];

    for (int i = 0; i < nAttrs; i++) {

        AttrCatEntry attrCatEntry;

        // Get attribute metadata
        ret = AttrCacheTable::getAttrCatEntry(relId, i, &attrCatEntry);
        if (ret != SUCCESS)
            return ret;

        int type = attrCatEntry.attrType;

        if (type == NUMBER) {

            if (!isNumber(record[i]))
                return E_ATTRTYPEMISMATCH;

            recordValues[i].nVal = atof(record[i]);
        }
        else if (type == STRING) {

   strcpy(recordValues[i].sVal, record[i]);
        }
    }

    //Insert record into block layer
    ret = BlockAccess::insert(relId, recordValues);

    return ret;
}
// int Algebra::select(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE], char attr[ATTR_SIZE], int op, char strVal[ATTR_SIZE]) {

//     int srcRelId = OpenRelTable::getRelId(srcRel);
//     if (srcRelId == E_RELNOTOPEN)
//         return E_RELNOTOPEN;

//     AttrCatEntry attrCatEntry;
//     if (AttrCacheTable::getAttrCatEntry(srcRelId, attr, &attrCatEntry) != SUCCESS)
//         return E_ATTRNOTEXIST;

//     /*** Convert strVal to an attribute of data type NUMBER or STRING ***/

//     Attribute attrVal;
//     int type = attrCatEntry.attrType;

//     if (type == NUMBER)
//     {
//         if (!isNumber(strVal))
//             return E_ATTRTYPEMISMATCH;

//         attrVal.nVal = atof(strVal);
//     }
//     else if (type == STRING)
//     {
//         // copy strVal to attrVal.sVal
//         strcpy(attrVal.sVal, strVal);
//     }

//     /*** Creating and opening the target relation ***/
//     // Prepare arguments for createRel() in the following way:
//     // get RelcatEntry of srcRel using RelCacheTable::getRelCatEntry()
//     RelCatEntry srcRelEntry;
//     RelCacheTable::getRelCatEntry(srcRelId, &srcRelEntry);
//     int src_nAttrs = srcRelEntry.numAttrs;


//     /* let attr_names[src_nAttrs][ATTR_SIZE] be a 2D array of type char
//         (will store the attribute names of rel). */
//     // let attr_types[src_nAttrs] be an array of type int
//     char attr_names[src_nAttrs][ATTR_SIZE];
//     int attr_types[src_nAttrs];
//     /*iterate through 0 to src_nAttrs-1 :
//         get the i'th attribute's AttrCatEntry using AttrCacheTable::getAttrCatEntry()
//         fill the attr_names, attr_types arrays that we declared with the entries
//         of corresponding attributes
//     */
//   for (int i = 0; i < src_nAttrs; i++) {

//         AttrCatEntry temp;
//         AttrCacheTable::getAttrCatEntry(srcRelId, i, &temp);

//         strcpy(attr_names[i], temp.attrName);
//         attr_types[i] = temp.attrType;
//     }
//     /* Create the relation for target relation by calling Schema::createRel()
//        by providing appropriate arguments */
//     // if the createRel returns an error code, then return that value.
//      int ret = Schema::createRel(targetRel, src_nAttrs, attr_names, attr_types);
//     if (ret != SUCCESS)
//         return ret;

//     /* Open the newly created target relation by calling OpenRelTable::openRel()
//        method and store the target relid */
//     /* If opening fails, delete the target relation by calling Schema::deleteRel()
//        and return the error value returned from openRel() */
//        int targetRelId = OpenRelTable::openRel(targetRel);

//     if (targetRelId < 0) {
//         Schema::deleteRel(targetRel);
//         return targetRelId;
//     }
// RelCacheTable::resetSearchIndex(srcRelId);
// AttrCacheTable::resetSearchIndex(srcRelId, attr);


//     Attribute record[src_nAttrs];


//     while (BlockAccess::search(srcRelId, record, attr, attrVal, op) == SUCCESS) {

//         ret = BlockAccess::insert(targetRelId, record);

//         if (ret != SUCCESS) {

//             Schema::closeRel(targetRel);
//             Schema::deleteRel(targetRel);

//             return ret;
//         }
//     }

//     // Close the targetRel by calling closeRel() method of schema layer
//    Schema::closeRel(targetRel);
//     return SUCCESS;
// }

int Algebra::select(char srcRel[ATTR_SIZE],
                    char targetRel[ATTR_SIZE],
                    char attr[ATTR_SIZE],
                    int op,
                    char strVal[ATTR_SIZE])
{
    ComparisonCount=0;
    //Step 1: Get relId
    int srcRelId = OpenRelTable::getRelId(srcRel);
    if (srcRelId == E_RELNOTOPEN)
        return E_RELNOTOPEN;

    //Step 2: Get attribute metadata
    AttrCatEntry attrCatEntry;
    int ret = AttrCacheTable::getAttrCatEntry(srcRelId, attr, &attrCatEntry);
    if (ret != SUCCESS)
        return E_ATTRNOTEXIST;

    //Step 3: Convert value
    Attribute attrVal;
    int type = attrCatEntry.attrType;

    if (type == NUMBER)
    {
        if (!isNumber(strVal))
            return E_ATTRTYPEMISMATCH;

        attrVal.nVal = atof(strVal);
    }
    else
    {
        strcpy(attrVal.sVal, strVal);
    }

    //Step 4: Get schema of source relation
    RelCatEntry srcRelEntry;
    RelCacheTable::getRelCatEntry(srcRelId, &srcRelEntry);

    int src_nAttrs = srcRelEntry.numAttrs;

    char attr_names[src_nAttrs][ATTR_SIZE];
    int attr_types[src_nAttrs];

    for (int i = 0; i < src_nAttrs; i++)
    {
        AttrCatEntry temp;
        AttrCacheTable::getAttrCatEntry(srcRelId, i, &temp);

        strcpy(attr_names[i], temp.attrName);
        attr_types[i] = temp.attrType;
    }

    //Step 5: Create target relation
    ret = Schema::createRel(targetRel, src_nAttrs, attr_names, attr_types);
    if (ret != SUCCESS)
        return ret;

    //Step 6: Open target relation
    int targetRelId = OpenRelTable::openRel(targetRel);

    //FIX: check properly
    if (targetRelId < 0 || targetRelId >= MAX_OPEN)
    {
        Schema::deleteRel(targetRel);
        return targetRelId;
    }

    //Step 7: Reset search indices (VERY IMPORTANT)
    RelCacheTable::resetSearchIndex(srcRelId);
    AttrCacheTable::resetSearchIndex(srcRelId, attr);

    Attribute record[src_nAttrs];

    //Step 8: Fetch + insert matching records
    while (BlockAccess::search(srcRelId, record, attr, attrVal, op) == SUCCESS)
    {
        ret = BlockAccess::insert(targetRelId, record);

        if (ret != SUCCESS)
        {
            Schema::closeRel(targetRel);
            Schema::deleteRel(targetRel);
            return ret;
        }
    }

    //Step 9: Close target relation
    Schema::closeRel(targetRel);
    
    printf("Total comparisons = %lld\n",ComparisonCount);
    return SUCCESS;
}
int Algebra::project(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE]) {

    int srcRelId =OpenRelTable::getRelId(srcRel);

    // if srcRel is not open in open relation table, return E_RELNOTOPEN
      if (srcRelId == E_RELNOTOPEN)
        return E_RELNOTOPEN;
    // get RelCatEntry of srcRel using RelCacheTable::getRelCatEntry()
    RelCatEntry relCatEntry;
    RelCacheTable::getRelCatEntry(srcRelId, &relCatEntry);
    // get the no. of attributes present in relation from the fetched RelCatEntry.
     int numAttrs = relCatEntry.numAttrs;
    // attrNames and attrTypes will be used to store the attribute names
    // and types of the source relation respectively
    char attrNames[numAttrs][ATTR_SIZE];
    int attrTypes[numAttrs];

    /*iterate through every attribute of the source relation :
        - get the AttributeCat entry of the attribute with offset.
          (using AttrCacheTable::getAttrCatEntry())
        - fill the arrays `attrNames` and `attrTypes` that we declared earlier
          with the data about each attribute
    */

    for (int i = 0; i < numAttrs; i++) {
        AttrCatEntry attrCatEntry;
        AttrCacheTable::getAttrCatEntry(srcRelId, i, &attrCatEntry);

        strcpy(attrNames[i], attrCatEntry.attrName);
        attrTypes[i] = attrCatEntry.attrType;
    }

    /*** Creating and opening the target relation ***/

    // Create a relation for target relation by calling Schema::createRel()
     int ret = Schema::createRel(targetRel, numAttrs, attrNames, attrTypes);
    // if the createRel returns an error code, then return that value.
    if (ret != SUCCESS)
        return ret;
    // Open the newly created target relation by calling OpenRelTable::openRel()
    // and get the target relid

    // If opening fails, delete the target relation by calling Schema::deleteRel() of
    // return the error value returned from openRel().
      int targetRelId = OpenRelTable::openRel(targetRel);

    if (targetRelId < 0) {
        Schema::deleteRel(targetRel);
        return targetRelId;
    }


    /*** Inserting projected records into the target relation ***/

    // Take care to reset the searchIndex before calling the project function
    // using RelCacheTable::resetSearchIndex()
RelCacheTable::resetSearchIndex(srcRelId);
// AttrCacheTable::resetSearchIndex(srcRelId, attr);
    Attribute record[numAttrs];


    while (BlockAccess::project(srcRelId, record) == SUCCESS)
    {
        // record will contain the next record

        // ret = BlockAccess::insert(targetRelId, proj_record);
            ret = BlockAccess::insert(targetRelId, record);
        if (ret != SUCCESS) {
            Schema::closeRel(targetRel);
    Schema::deleteRel(targetRel);
    return ret;
        }
    }

    // Close the targetRel by calling Schema::closeRel()
      Schema::closeRel(targetRel);
    return SUCCESS;
}
int Algebra::project(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE], int tar_nAttrs, char tar_Attrs[][ATTR_SIZE]) {

    int srcRelId = OpenRelTable::getRelId(srcRel);

    // if srcRel is not open in open relation table, return E_RELNOTOPEN
    if (srcRelId == E_RELNOTOPEN)
        return E_RELNOTOPEN;
    // get RelCatEntry of srcRel using RelCacheTable::getRelCatEntry()
    RelCatEntry srcRelEntry;
    RelCacheTable::getRelCatEntry(srcRelId, &srcRelEntry);
    int src_nAttrs = srcRelEntry.numAttrs;
    // get the no. of attributes present in relation from the fetched RelCatEntry.
     int attr_offset[tar_nAttrs];
    int attr_types[tar_nAttrs];

       for (int i = 0; i < tar_nAttrs; i++) {
        bool found = false;
        for (int j = 0; j < src_nAttrs; j++) {
            AttrCatEntry attrCatEntry;
            AttrCacheTable::getAttrCatEntry(srcRelId, j, &attrCatEntry);
            if (strcmp(attrCatEntry.attrName, tar_Attrs[i]) == 0) {
                attr_offset[i] = j;          // save offset
                attr_types[i] = attrCatEntry.attrType; // save type
                found = true;
                break;
            }
        }
        if (!found) return E_ATTRNOTEXIST; // attribute not found in source
    }

    /*** Creating and opening the target relation ***/

    // Create a relation for target relation by calling Schema::createRel()

    // if the createRel returns an error code, then return that value.
    int ret = Schema::createRel(targetRel, tar_nAttrs, tar_Attrs, attr_types);
    if (ret != SUCCESS) return ret;
    // Open the newly created target relation by calling OpenRelTable::openRel()
    // and get the target relid

    // If opening fails, delete the target relation by calling Schema::deleteRel()
    // and return the error value from openRel()

       int targetRelId = OpenRelTable::openRel(targetRel);
    if (targetRelId < 0) {
        Schema::deleteRel(targetRel);
        return targetRelId;
    }
    /*** Inserting projected records into the target relation ***/

    // Take care to reset the searchIndex before calling the project function
    // using RelCacheTable::resetSearchIndex()
       RelCacheTable::resetSearchIndex(srcRelId);
   Attribute src_record[src_nAttrs];
    Attribute proj_record[tar_nAttrs];

    while (BlockAccess::project(srcRelId, src_record) == SUCCESS) {
        // the variable `record` will contain the next record

        //iterate through 0 to tar_attrs-1:
        //    proj_record[attr_iter] = record[attr_offset[attr_iter]]
          for (int i = 0; i < tar_nAttrs; i++) {
            proj_record[i] = src_record[attr_offset[i]];
        }

        ret = BlockAccess::insert(targetRelId, proj_record);

        if (ret != SUCCESS) {
         Schema::closeRel(targetRel);
            Schema::deleteRel(targetRel);
            return ret;
        }
    }

     Schema::closeRel(targetRel);

    return SUCCESS;
}
// Stage 12
int Algebra::join(char srcRelation1[ATTR_SIZE], char srcRelation2[ATTR_SIZE], char targetRelation[ATTR_SIZE], char attribute1[ATTR_SIZE], char attribute2[ATTR_SIZE]) {

    // get the srcRelation1's rel-id using OpenRelTable::getRelId() method
    int srcRelId1 = OpenRelTable::getRelId(srcRelation1);

    // get the srcRelation2's rel-id using OpenRelTable::getRelId() method
    int srcRelId2 = OpenRelTable::getRelId(srcRelation2);

    // if either of the two source relations is not open
    if (srcRelId1 == E_RELNOTOPEN || srcRelId2 == E_RELNOTOPEN) {
        return E_RELNOTOPEN;
    }

    AttrCatEntry attrCatEntry1, attrCatEntry2;

    // get attrCatEntry1 = attribute1 of srcRelation1
    int ret1 = AttrCacheTable::getAttrCatEntry(srcRelId1, attribute1, &attrCatEntry1);
    // get attrCatEntry2 = attribute2 of srcRelation2
    int ret2 = AttrCacheTable::getAttrCatEntry(srcRelId2, attribute2, &attrCatEntry2);

    // if attribute1 is not present in srcRelation1 or attribute2 is not present in srcRelation2
    if (ret1 == E_ATTRNOTEXIST || ret2 == E_ATTRNOTEXIST) {
        return E_ATTRNOTEXIST;
    }

    // if attribute1 and attribute2 are of different types
    if (attrCatEntry1.attrType != attrCatEntry2.attrType) {
        return E_ATTRTYPEMISMATCH;
    }

    // check for duplicate attribute names between the two relations
    // (excluding the join attributes attribute1 and attribute2)
    RelCatEntry relCatEntry1, relCatEntry2;
    RelCacheTable::getRelCatEntry(srcRelId1, &relCatEntry1);
    RelCacheTable::getRelCatEntry(srcRelId2, &relCatEntry2);

    int numOfAttributes1 = relCatEntry1.numAttrs;
    int numOfAttributes2 = relCatEntry2.numAttrs;

    // iterate through all attribute pairs to check for duplicates (excluding join attrs)
    for (int i = 0; i < numOfAttributes1; i++) {
        AttrCatEntry attrEntry1;
        AttrCacheTable::getAttrCatEntry(srcRelId1, i, &attrEntry1);

        for (int j = 0; j < numOfAttributes2; j++) {
            AttrCatEntry attrEntry2;
            AttrCacheTable::getAttrCatEntry(srcRelId2, j, &attrEntry2);

            // skip if either is the join attribute (attribute2 of rel2 is excluded from target)
            if (strcmp(attrEntry2.attrName, attribute2) == 0) {
                continue;
            }

            // if a non-join attribute of rel1 has the same name as a non-join attribute of rel2
            if (strcmp(attrEntry1.attrName, attrEntry2.attrName) == 0) {
                return E_DUPLICATEATTR;
            }
        }
    }

    // if rel2 does not have an index on attr2, create it
    if (attrCatEntry2.rootBlock == -1) {
        int bPlusRet = BPlusTree::bPlusCreate(srcRelId2, attribute2);
        if (bPlusRet != SUCCESS) {
            return bPlusRet; // E_DISKFULL
        }
    }

    int numOfAttributesInTarget = numOfAttributes1 + numOfAttributes2 - 1;
    // target has one less attribute because the join attribute of rel2 is excluded

    char targetRelAttrNames[numOfAttributesInTarget][ATTR_SIZE];
    int targetRelAttrTypes[numOfAttributesInTarget];

    // fill targetRelAttrNames and targetRelAttrTypes:
    // first all attributes from srcRelation1, then all from srcRelation2 except attribute2
    int targetIdx = 0;

    for (int i = 0; i < numOfAttributes1; i++) {
        AttrCatEntry attrEntry;
        AttrCacheTable::getAttrCatEntry(srcRelId1, i, &attrEntry);
        strcpy(targetRelAttrNames[targetIdx], attrEntry.attrName);
        targetRelAttrTypes[targetIdx] = attrEntry.attrType;
        targetIdx++;
    }

    for (int j = 0; j < numOfAttributes2; j++) {
        AttrCatEntry attrEntry;
        AttrCacheTable::getAttrCatEntry(srcRelId2, j, &attrEntry);
        // exclude the join attribute (attribute2) from srcRelation2
        if (strcmp(attrEntry.attrName, attribute2) == 0) {
            continue;
        }
        strcpy(targetRelAttrNames[targetIdx], attrEntry.attrName);
        targetRelAttrTypes[targetIdx] = attrEntry.attrType;
        targetIdx++;
    }

    // create the target relation
    int createRet = Schema::createRel(targetRelation, numOfAttributesInTarget, targetRelAttrNames, targetRelAttrTypes);
    if (createRet != SUCCESS) {
        return createRet;
    }

    // open the target relation
    int targetRelId = OpenRelTable::openRel(targetRelation);
    if (targetRelId < 0) {
        // no free entries left in the Open Relation Table
        Schema::deleteRel(targetRelation);
        return targetRelId;
    }

    Attribute record1[numOfAttributes1];
    Attribute record2[numOfAttributes2];
    Attribute targetRecord[numOfAttributesInTarget];

    // reset the search index of srcRelation1
    RelCacheTable::resetSearchIndex(srcRelId1);

    // iterate over every record in srcRelation1
    while (BlockAccess::project(srcRelId1, record1) == SUCCESS) {

        // reset the search index of srcRelation2 before each inner loop
        RelCacheTable::resetSearchIndex(srcRelId2);

        // reset the search index of attribute2 in the attribute cache
        AttrCacheTable::resetSearchIndex(srcRelId2, attribute2);

        // fetch every record from srcRelation2 where attribute2 == record1[attribute1.offset]
        while (BlockAccess::search(
            srcRelId2, record2, attribute2, record1[attrCatEntry1.offset], EQ
        ) == SUCCESS) 
        {

            // copy all attributes from record1 into targetRecord
            for (int i = 0; i < numOfAttributes1; i++) 
            {
                targetRecord[i] = record1[i];
            }

            // copy all attributes from record2 except attribute2 into targetRecord
            int targetIdx = numOfAttributes1;
            for (int j = 0; j < numOfAttributes2; j++) 
            {
                AttrCatEntry attrEntry;
                AttrCacheTable::getAttrCatEntry(srcRelId2, j, &attrEntry);
                if (strcmp(attrEntry.attrName, attribute2) == 0) {
                    continue;
                }
                targetRecord[targetIdx++] = record2[j];
            }

            // insert the combined record into the target relation
            int insertRet = BlockAccess::insert(targetRelId, targetRecord);
            if (insertRet != SUCCESS) 
            {
                // insert failed — disk is full
                OpenRelTable::closeRel(targetRelId);
                Schema::deleteRel(targetRelation);
                return E_DISKFULL;
            }
        }
    }

    // close the target relation
    OpenRelTable::closeRel(targetRelId);
    return SUCCESS;
}
// #include "Algebra.h"
// #include "../Cache/RelCacheTable.h"
// #include "../Cache/AttrCacheTable.h"
// #include "../Cache/OpenRelTable.h"
// #include "../BlockAccess/BlockAccess.h"
// #include "../Buffer/BlockBuffer.h"
// #include "../Schema/Schema.h"
// #include <cstdio>
// #include <cstring>
// #include <cstdlib>

// // Helper: checks if string can be parsed as float
// static bool isNumber(char* str) {
//     int len;
//     float tmp;
//     int r = sscanf(str, "%f %n", &tmp, &len);
//     return (r == 1 && len == (int)strlen(str));
// }
// // Stage 8
// /* used to select all the records that satisfy a condition */
// // int Algebra::select(char srcRel[ATTR_SIZE], char tgtRel[ATTR_SIZE],
// //                     char attr[ATTR_SIZE], int op, char strVal[ATTR_SIZE]) {

// //     // get relation id
// //     int relId = OpenRelTable::getRelId(srcRel);
// //     if (relId == E_RELNOTOPEN)
// //         return E_RELNOTOPEN;

// //     // get attribute catalog entry for the search attribute
// //     AttrCatEntry searchAttr;
// //     if (AttrCacheTable::getAttrCatEntry(relId, attr, &searchAttr) != SUCCESS)
// //         return E_ATTRNOTEXIST;

// //     // convert string value to Attribute
// //     Attribute attrVal;
// //     if (searchAttr.attrType == NUMBER) {
// //         if (!isNumber(strVal))
// //             return E_ATTRTYPEMISMATCH;
// //         attrVal.nVal = atof(strVal);
// //     } else {
// //         strcpy(attrVal.sVal, strVal);
// //     }

// //     // reset search index
// //     RelCacheTable::resetSearchIndex(relId);

// //     // get relation catalog entry
// //     RelCatEntry relCatEntry;
// //     RelCacheTable::getRelCatEntry(relId, &relCatEntry);

// //     /******** Print header ********/
// //     printf("|");
// //     for (int i = 0; i < relCatEntry.numAttrs; i++) {
// //         AttrCatEntry temp;
// //         AttrCacheTable::getAttrCatEntry(relId, i, &temp);  // get by index
// //         printf(" %s |", temp.attrName);
// //     }
// //     printf("\n");

// //     /******** Scan records ********/
// //     while (true) {
// //         RecId recId = BlockAccess::linearSearch(relId, attr, attrVal, op);

// //         if (recId.block == -1 && recId.slot == -1)
// //             break;

// //         // get record from block
// //         RecBuffer recBuf(recId.block);
// //         Attribute* record = new Attribute[relCatEntry.numAttrs];
// //         recBuf.getRecord(record, recId.slot);

// //         // print the record
// //         printf("|");
// //         for (int i = 0; i < relCatEntry.numAttrs; i++) {
// //             AttrCatEntry temp;
// //             AttrCacheTable::getAttrCatEntry(relId, i, &temp);  // get by index

// //             if (temp.attrType == NUMBER)
// //                 printf(" %.0f |", record[i].nVal);  // print numbers
// //             else
// //                 printf(" %s |", record[i].sVal);   // print strings
// //         }
// //         printf("\n");

// //         delete[] record;
// //     }

// //     return SUCCESS;
// // }

// int Algebra::insert(char relName[ATTR_SIZE], int nAttrs, char record[][ATTR_SIZE]) {

//     if (strcmp(relName, RELCAT_RELNAME) == 0 ||
//         strcmp(relName, ATTRCAT_RELNAME) == 0)
//         return E_NOTPERMITTED;

//     int relId = OpenRelTable::getRelId(relName);
//     if (relId == E_RELNOTOPEN)
//         return E_RELNOTOPEN;

//     RelCatEntry relCatEntry;
//     int ret = RelCacheTable::getRelCatEntry(relId, &relCatEntry);
//     if (ret != SUCCESS)
//         return ret;

//     if (relCatEntry.numAttrs != nAttrs)
//         return E_NATTRMISMATCH;
//     Attribute recordValues[relCatEntry.numAttrs];

//     for (int i = 0; i < nAttrs; i++) {

//         AttrCatEntry attrCatEntry;

//         // Get attribute metadata
//         ret = AttrCacheTable::getAttrCatEntry(relId, i, &attrCatEntry);
//         if (ret != SUCCESS)
//             return ret;

//         int type = attrCatEntry.attrType;

//         if (type == NUMBER) {

//             if (!isNumber(record[i]))
//                 return E_ATTRTYPEMISMATCH;

//             recordValues[i].nVal = atof(record[i]);
//         }
//         else if (type == STRING) {

//             strncpy(recordValues[i].sVal, record[i], ATTR_SIZE);
//             recordValues[i].sVal[ATTR_SIZE - 1] = '\0';
//         }
//     }

//     ret = BlockAccess::insert(relId, recordValues);

//     return ret;
// }

// int Algebra::select(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE],
//                     char attr[ATTR_SIZE], int op, char strVal[ATTR_SIZE])
// {
//     int srcRelId = OpenRelTable::getRelId(srcRel);

//     if(srcRelId == E_RELNOTOPEN)
//         return E_RELNOTOPEN;

//     AttrCatEntry attrCatEntry;

//     int ret = AttrCacheTable::getAttrCatEntry(srcRelId, attr, &attrCatEntry);

//     if(ret != SUCCESS)
//         return E_ATTRNOTEXIST;

//     Attribute attrVal;
//     int type = attrCatEntry.attrType;

//     if(type == NUMBER)
//     {
//         if(isNumber(strVal))
//             attrVal.nVal = atof(strVal);
//         else
//             return E_ATTRTYPEMISMATCH;
//     }
//     else
//     {
//         strcpy(attrVal.sVal, strVal);
//     }

//     RelCatEntry relEntry;
//     ret = RelCacheTable::getRelCatEntry(srcRelId, &relEntry);
//     if(ret != SUCCESS)
//     return ret;
//     int src_nAttrs = relEntry.numAttrs;

//     char attr_names[src_nAttrs][ATTR_SIZE];
//     int attr_types[src_nAttrs];

//     for(int i=0;i<src_nAttrs;i++)
//     {
//         AttrCatEntry entry;
//         ret = AttrCacheTable::getAttrCatEntry(srcRelId, i, &entry);
//         if(ret != SUCCESS)
//         return ret;
//         strcpy(attr_names[i], entry.attrName);
//         attr_types[i] = entry.attrType;
//     }

//     ret = Schema::createRel(targetRel, src_nAttrs, attr_names, attr_types);

//     if(ret != SUCCESS)
//         return ret;

//     int targetRelId = OpenRelTable::openRel(targetRel);

//     if(targetRelId < 0)
//     {
//         Schema::deleteRel(targetRel);
//         return targetRelId;
//     }
//     RelCacheTable::resetSearchIndex(srcRelId);
//     AttrCacheTable::resetSearchIndex(srcRelId, attr);

//     Attribute record[src_nAttrs];

//     while(BlockAccess::search(srcRelId, record, attr, attrVal, op) == SUCCESS)
//     {
//         ret = BlockAccess::insert(targetRelId, record);

//         if(ret != SUCCESS)
//         {
//             Schema::closeRel(targetRel);
//             Schema::deleteRel(targetRel);
//             return ret;
//         }
//     }


//     Schema::closeRel(targetRel);

//     return SUCCESS;
// }
// int Algebra::project(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE]) {

//     int srcRelId = OpenRelTable::getRelId(srcRel);

//     if(srcRelId == E_RELNOTOPEN)
//         return E_RELNOTOPEN;

//     RelCatEntry relCatEntry;

//     int ret = RelCacheTable::getRelCatEntry(srcRelId, &relCatEntry);
//     if(ret != SUCCESS)
//         return ret;

//     int numAttrs = relCatEntry.numAttrs;

//     char attrNames[numAttrs][ATTR_SIZE];
//     int attrTypes[numAttrs];

//     for(int i = 0; i < numAttrs; i++) {

//         AttrCatEntry attrEntry;

//         ret = AttrCacheTable::getAttrCatEntry(srcRelId, i, &attrEntry);
//         if(ret != SUCCESS)
//             return ret;

//         strcpy(attrNames[i], attrEntry.attrName);
//         attrTypes[i] = attrEntry.attrType;
//     }

//     /*** Create target relation ***/

//     ret = Schema::createRel(targetRel, numAttrs, attrNames, attrTypes);

//     if(ret != SUCCESS)
//         return ret;

//     /*** Open target relation ***/

//     int targetRelId = OpenRelTable::openRel(targetRel);

//     if(targetRelId < 0) {
//         Schema::deleteRel(targetRel);
//         return targetRelId;
//     }

//     /*** Insert projected records ***/

//     RelCacheTable::resetSearchIndex(srcRelId);

//     Attribute record[numAttrs];

//     while(BlockAccess::project(srcRelId, record) == SUCCESS) {

//         ret = BlockAccess::insert(targetRelId, record);

//         if(ret != SUCCESS) {
//             Schema::closeRel(targetRel);
//             Schema::deleteRel(targetRel);
//             return ret;
//         }
//     }

//     Schema::closeRel(targetRel);

//     return SUCCESS;
// }
// int Algebra::project(char srcRel[ATTR_SIZE], char targetRel[ATTR_SIZE],
//                      int tar_nAttrs, char tar_Attrs[][ATTR_SIZE]) {

//     int srcRelId = OpenRelTable::getRelId(srcRel);

//     if (srcRelId == E_RELNOTOPEN)
//         return E_RELNOTOPEN;

//     RelCatEntry relCatEntry;
//     int ret = RelCacheTable::getRelCatEntry(srcRelId, &relCatEntry);

//     if (ret != SUCCESS)
//         return ret;

//     int src_nAttrs = relCatEntry.numAttrs;

//     int attr_offset[tar_nAttrs];
//     int attr_types[tar_nAttrs];

//     /*** Check attributes exist in source relation ***/
//     for (int i = 0; i < tar_nAttrs; i++) {

//         AttrCatEntry attrEntry;

//         ret = AttrCacheTable::getAttrCatEntry(srcRelId, tar_Attrs[i], &attrEntry);

//         if (ret != SUCCESS)
//             return E_ATTRNOTEXIST;

//         attr_offset[i] = attrEntry.offset;
//         attr_types[i] = attrEntry.attrType;
//     }

//     /*** Create target relation ***/
//     ret = Schema::createRel(targetRel, tar_nAttrs, tar_Attrs, attr_types);

//     if (ret != SUCCESS)
//         return ret;

//     /*** Open target relation ***/
//     int targetRelId = OpenRelTable::openRel(targetRel);

//     if (targetRelId < 0) {
//         Schema::deleteRel(targetRel);
//         return targetRelId;
//     }

//     /*** Reset search index before projection ***/
//     RelCacheTable::resetSearchIndex(srcRelId);

//     Attribute record[src_nAttrs];

//     while (BlockAccess::project(srcRelId, record) == SUCCESS) {

//         Attribute proj_record[tar_nAttrs];

//         for (int i = 0; i < tar_nAttrs; i++) {
//             proj_record[i] = record[attr_offset[i]];
//         }

//         ret = BlockAccess::insert(targetRelId, proj_record);

//         if (ret != SUCCESS) {
//             Schema::closeRel(targetRel);
//             Schema::deleteRel(targetRel);
//             return ret;
//         }
//     }

//     Schema::closeRel(targetRel);

//     return SUCCESS;
// }