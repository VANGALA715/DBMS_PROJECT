#include "Frontend.h"

#include <cstring>
#include <iostream>

int Frontend::create_table(char relname[ATTR_SIZE], int no_attrs,
                           char attributes[][ATTR_SIZE], int type_attrs[]) {
  return Schema::createRel(relname, no_attrs, attributes, type_attrs);
}

int Frontend::drop_table(char relname[ATTR_SIZE]) {
  return Schema::deleteRel(relname);
}

int Frontend::open_table(char relname[ATTR_SIZE]) {
  return Schema::openRel(relname);
}

int Frontend::close_table(char relname[ATTR_SIZE]) {
  return Schema::closeRel(relname);
}

int Frontend::alter_table_rename(char relname_from[ATTR_SIZE],
                                 char relname_to[ATTR_SIZE]) {
  // return SUCCESS;
  return Schema::renameRel(relname_from, relname_to);
}

int Frontend::alter_table_rename_column(char relname[ATTR_SIZE],
                                        char attrname_from[ATTR_SIZE],
                                        char attrname_to[ATTR_SIZE]) {
  // return SUCCESS;
  return Schema::renameAttr(relname, attrname_from, attrname_to);
}

int Frontend::create_index(char relname[ATTR_SIZE], char attrname[ATTR_SIZE]) {
  return Schema::createIndex(relname,attrname);
}

int Frontend::drop_index(char relname[ATTR_SIZE], char attrname[ATTR_SIZE]) {
  return Schema::dropIndex(relname,attrname);
}

int Frontend::insert_into_table_values(char relname[ATTR_SIZE], int attr_count, char attr_values[][ATTR_SIZE]) {
  // return Algebra::insert(relname, attr_count, attr_values);
   return Algebra::insert(relname, attr_count, attr_values);
}

int Frontend::select_from_table(char relname_source[ATTR_SIZE],
                                char relname_target[ATTR_SIZE]) {
  int ret = Algebra::project(relname_source, relname_target); //copying srcrel
    return ret;
}

int Frontend::select_attrlist_from_table(char relname_source[ATTR_SIZE],
                                         char relname_target[ATTR_SIZE],
                                         int attr_count,
                                         char attr_list[][ATTR_SIZE]) {
     int ret = Algebra::project(relname_source, relname_target, attr_count, attr_list);
     //projecting  the required attrs from src rel
    // Return SUCCESS or the error code from Algebra
    return ret;
}

int Frontend::select_from_table_where(char relname_source[ATTR_SIZE],
                                      char relname_target[ATTR_SIZE],
                                      char attribute[ATTR_SIZE], int op,
                                      char value[ATTR_SIZE]) {
 int ret = Algebra::select(relname_source, relname_target, attribute, op, value);  

    // Return SUCCESS or any error code from Algebra
    return ret;
}

int Frontend::select_attrlist_from_table_where(
    char relname_source[ATTR_SIZE], char relname_target[ATTR_SIZE],
    int attr_count, char attr_list[][ATTR_SIZE],
    char attribute[ATTR_SIZE], int op, char value[ATTR_SIZE]) {
     int ret;
    ret = Algebra::select(relname_source, TEMP, attribute, op, value);
    if (ret != SUCCESS) {
        return ret;  // propagate error from select
    }
    // TEMP will contain all the attributes of the source relation as it is the
    // result of a select operation
    int tempRelId = OpenRelTable::openRel(TEMP);
    if (tempRelId < 0) {
        Schema::deleteRel(TEMP);
        return tempRelId;  // return error from openRel
    }
    ret = Algebra::project(TEMP, relname_target, attr_count, attr_list);
      Schema::closeRel(TEMP);
    Schema::deleteRel(TEMP);
    return ret;
}

int Frontend::select_from_join_where(char relname_source_one[ATTR_SIZE],
                                     char relname_source_two[ATTR_SIZE],
                                     char relname_target[ATTR_SIZE],
                                     char join_attr_one[ATTR_SIZE],
                                     char join_attr_two[ATTR_SIZE]) {
  return Algebra::join(relname_source_one,relname_source_two, relname_target, join_attr_one, join_attr_two);
}

int Frontend::select_attrlist_from_join_where(
    char relname_source_one[ATTR_SIZE],
    char relname_source_two[ATTR_SIZE], char relname_target[ATTR_SIZE],
    char join_attr_one[ATTR_SIZE], char join_attr_two[ATTR_SIZE],
    int attr_count, char attr_list[][ATTR_SIZE]) 
{
 
    int ret;

    char temp_rel[] = "TEMP";

    // Step 1: Perform JOIN -> TEMP relation
    ret = Algebra::join(
        relname_source_one,
        relname_source_two,
        temp_rel,
        join_attr_one,
        join_attr_two
    );

    if (ret != SUCCESS) {
        return ret;
    }

    // Step 2: Open TEMP relation
    int relid = OpenRelTable::openRel(temp_rel);

    if (relid < 0) {
        // If open fails-> delete TEMP and return error
        Schema::deleteRel(temp_rel);
        return relid;
    }

    // Step 3: Project required attributes -> target relation
    ret = Algebra::project(
        temp_rel,
        relname_target,
        attr_count,
        attr_list
    );

    // Step 4: Close TEMP relation
    OpenRelTable::closeRel(relid);

    // Step 5: Delete TEMP relation
    Schema::deleteRel(temp_rel);

    if (ret != SUCCESS) {
        return ret;
    }

    return SUCCESS;

}

int Frontend::custom_function(int argc, char argv[][ATTR_SIZE]) {
  return SUCCESS;
}