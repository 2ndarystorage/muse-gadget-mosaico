#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
bool muse_photo_files_select(const char *dir,const char *current,int direction,char *name,int *position,int *total);
bool muse_photo_files_save(const char *dir,const uint8_t *jpeg,size_t len);
/* Reversible deletion: rename into .trash on the same filesystem. */
bool muse_photo_files_delete(const char *dir,const char *name);
bool muse_photo_files_restore(const char *dir,const char *name);
