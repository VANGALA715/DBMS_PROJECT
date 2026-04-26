// Stage 4
 #include <cstdio>
 #include <cstring>
 #include <iostream>
 #include "Buffer/StaticBuffer.h"
 #include "Cache/OpenRelTable.h"
 #include "Disk_Class/Disk.h"
 #include "FrontendInterface/FrontendInterface.h"
 
  int main(int argc, char *argv[]) {
  Disk disk_run;
  StaticBuffer buffer;
  OpenRelTable cache;

  return FrontendInterface::handleFrontend(argc, argv);
}
// // STAGE 3--> 2nd modification & Exercise
// #include <cstdio>
// #include <cstring>
// #include <iostream>
// #include "Buffer/StaticBuffer.h"
// #include "Cache/OpenRelTable.h"
// #include "Disk_Class/Disk.h"

// int main(int argc, char *argv[]) 
//   { 
//     Disk disk_run;
//     StaticBuffer buffer;
//      OpenRelTable cache;
// RelCatEntry relCatEntry;
// AttrCatEntry attrCatEntry;

//     for(int i=0 ; i <= 2; i++)
//      { 
//       int ret = RelCacheTable::getRelCatEntry(i,&relCatEntry);
//       if(ret != SUCCESS)
//         {
//           std::cout << "Error fetching RelCat entry\n";
//           return 1;
//         }
//          // Print relation name
//          printf("Relation: %s\n",relCatEntry.relName);
          
//          for (int j = 0; j < relCatEntry.numAttrs; j++)
//         {
//             ret = AttrCacheTable::getAttrCatEntry(i, j, &attrCatEntry);
//             if (ret != SUCCESS)
//             {
//                 std::cout << "Error fetching AttrCat entry\n";
//                 return 1;
//             }
//         printf("  %s: %s\n",
//       attrCatEntry.attrName,
//       (attrCatEntry.attrType == NUMBER ? "NUM" : "STR"));
//       }
// }
// return 0;
// }


//  STAGE 3 1st
// #include <cstdio>
// #include <cstring>
// #include <iostream>

// #include "Buffer/StaticBuffer.h"
// #include "Cache/OpenRelTable.h"
// #include "Disk_Class/Disk.h"

// int main(int argc, char *argv[]) {

//     Disk disk_run;
//     StaticBuffer buffer;
//     // Relation Catalog buffer
//     RecBuffer relCatBuffer(RELCAT_BLOCK);
//     HeadInfo relCatHeader;
//     relCatBuffer.getHeader(&relCatHeader);

//     // Loop through all relations in Relation Catalog
//     for (int i = 0; i < relCatHeader.numEntries; i++) {

//         // Read one relation catalog record
//         Attribute relCatRecord[RELCAT_NO_ATTRS];
//         relCatBuffer.getRecord(relCatRecord, i);

//         printf("Relation: %s\n",
//               relCatRecord[RELCAT_REL_NAME_INDEX].sVal);

//         // ---- IMPORTANT PART ----
//         // Traverse Attribute Catalog across MULTIPLE BLOCKS
//         int attrBlock = ATTRCAT_BLOCK;

//         while (attrBlock != -1) {

//             RecBuffer attrCatBuffer(attrBlock);
//             HeadInfo attrCatHeader;
//             attrCatBuffer.getHeader(&attrCatHeader);

//             // Loop through attributes in current attribute catalog block
//             for (int j = 0; j < attrCatHeader.numEntries; j++) {

//                 Attribute attrCatRecord[ATTRCAT_NO_ATTRS];
//                 attrCatBuffer.getRecord(attrCatRecord, j);              
                
//             // Check if attribute belongs to current relation
//                  if (strcmp(
//                         attrCatRecord[ATTRCAT_REL_NAME_INDEX].sVal,
//                         relCatRecord[RELCAT_REL_NAME_INDEX].sVal
//                     ) == 0) {

//                     const char *attrType =
//                         (attrCatRecord[ATTRCAT_ATTR_TYPE_INDEX].nVal == NUMBER)
//                         ? "NUM"
//                         : "STR";

//                     printf("  %s: %s\n",
//                           attrCatRecord[ATTRCAT_ATTR_NAME_INDEX].sVal,
//                           attrType);
//                             }
            
// }
//             // Move to next attribute catalog block
//             attrBlock = attrCatHeader.rblock;
//         }

//         printf("\n");
//     }

//     return 0;
// }











//Exercise 1 

// #include <cstdio>
// #include <cstring>
// #include "Buffer/StaticBuffer.h"
// #include "Cache/OpenRelTable.h"
// #include "Disk_Class/Disk.h"
// int main(int argc, char *argv[]) {

//     // Initialize disk (constructor + destructor logic)
//     Disk disk_run;

//     // Relation Catalog buffer
//     RecBuffer relCatBuffer(RELCAT_BLOCK);
//     HeadInfo relCatHeader;
//     relCatBuffer.getHeader(&relCatHeader);

//     // Loop through all relations in Relation Catalog
//     for (int i = 0; i < relCatHeader.numEntries; i++) {

//         // Read one relation catalog record
//         Attribute relCatRecord[RELCAT_NO_ATTRS];
//         relCatBuffer.getRecord(relCatRecord, i);

//         printf("Relation: %s\n",
//               relCatRecord[RELCAT_REL_NAME_INDEX].sVal);

//         // ---- IMPORTANT PART ----
//         // Traverse Attribute Catalog across MULTIPLE BLOCKS
//         int attrBlock = ATTRCAT_BLOCK;

//         while (attrBlock != -1) {

//             RecBuffer attrCatBuffer(attrBlock);
//             HeadInfo attrCatHeader;
//             attrCatBuffer.getHeader(&attrCatHeader);

//             // Loop through attributes in current attribute catalog block
//             for (int j = 0; j < attrCatHeader.numEntries; j++) 
//             {

//                 Attribute attrCatRecord[ATTRCAT_NO_ATTRS];
//                 attrCatBuffer.getRecord(attrCatRecord, j);

                

//                 //   if (strcmp(
//                 //         attrCatRecord[ATTRCAT_REL_NAME_INDEX].sVal,
//                 //         "Students") == 0 && strcmp(
//                 //         attrCatRecord[ATTRCAT_ATTR_NAME_INDEX].sVal,
//                 //         "Class") == 0)
//                 //           {
//                 //               strcpy( attrCatRecord[ATTRCAT_ATTR_NAME_INDEX].sVal , "Batch");
//                 //               attrCatBuffer.setRecord( attrCatRecord,j);
//                 //           }
//                 //       // Check if attribute belongs to current relation
//                  if (strcmp(
//                         attrCatRecord[ATTRCAT_REL_NAME_INDEX].sVal,
//                         relCatRecord[RELCAT_REL_NAME_INDEX].sVal
//                     ) == 0) {

//                     const char *attrType =
//                         (attrCatRecord[ATTRCAT_ATTR_TYPE_INDEX].nVal == NUMBER)
//                         ? "NUM"
//                         : "STR";

//                     printf("  %s: %s\n",
//                           attrCatRecord[ATTRCAT_ATTR_NAME_INDEX].sVal,
//                           attrType);
//                             }
            
//                   }
//             // Move to next attribute catalog block
//             attrBlock = attrCatHeader.rblock;
//         }

//         printf("\n");
//     }

//     return 0;
// }

