/*
   This file is part of GNUnet.
   Copyright (C) 2026 GNUnet e.V.

   GNUnet is free software: you can redistribute it and/or modify it
   under the terms of the GNU Affero General Public License as published
   by the Free Software Foundation, either version 3 of the License,
   or (at your option) any later version.

   GNUnet is distributed in the hope that it will be useful, but
   WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
   Affero General Public License for more details.

   You should have received a copy of the GNU Affero General Public License
   along with this program.  If not, see <http://www.gnu.org/licenses/>.

   SPDX-License-Identifier: AGPL3.0-or-later
 */
/*
 * @author Tobias Frisch
 * @file test_gnunet_chat_file_send.c
 */

#include "test_gnunet_chat.h"

#define TEST_UPLOAD_ID       "gnunet_chat_file_upload"
#define TEST_UPLOAD_FILENAME "gnunet_chat_file_upload_name"
#define TEST_UPLOAD_SECRET   "test_secret_file_upload"

void
on_gnunet_chat_file_upload_unindex(void *cls,
                                   struct GNUNET_CHAT_File *file,
                                   uint64_t completed,
                                   uint64_t size)
{
  struct GNUNET_CHAT_Handle *handle = (struct GNUNET_CHAT_Handle*) cls;

  ck_assert_ptr_nonnull(handle);
  ck_assert_ptr_nonnull(file);
  ck_assert_uint_le(completed, size);

  if (GNUNET_YES == GNUNET_CHAT_file_is_unindexing(file))
    return;

  ck_assert_uint_eq(completed, size);

  GNUNET_CHAT_disconnect(handle);
}

void
on_gnunet_chat_file_upload_download(void *cls,
                                    struct GNUNET_CHAT_File *file,
                                    uint64_t completed,
                                    uint64_t size)
{
  struct GNUNET_CHAT_Handle *handle = (struct GNUNET_CHAT_Handle*) cls;

  ck_assert_ptr_nonnull(handle);
  ck_assert_ptr_nonnull(file);
  ck_assert_uint_le(completed, size);

  if (GNUNET_YES == GNUNET_CHAT_file_is_downloading(file))
    return;

  ck_assert_int_eq(GNUNET_CHAT_file_unindex(
    file,
    on_gnunet_chat_file_upload_unindex,
    handle
  ), GNUNET_OK);
}

struct GNUNET_CHAT_Uri *uri;
struct GNUNET_SCHEDULER_Task *task;

void
on_gnunet_chat_file_upload_complete(void *cls)
{
  struct GNUNET_CHAT_Handle *handle = (struct GNUNET_CHAT_Handle*) cls;

  ck_assert_ptr_nonnull(handle);
  ck_assert_ptr_nonnull(uri);
  ck_assert_ptr_nonnull(task);

  task = NULL;

  struct GNUNET_CHAT_File *file = GNUNET_CHAT_request_file(handle, uri);

  ck_assert_ptr_nonnull(file);

  GNUNET_CHAT_uri_destroy(uri);
  uri = NULL;

  ck_assert_int_eq(GNUNET_CHAT_file_start_download(
    file,
    on_gnunet_chat_file_upload_download,
    handle
  ), GNUNET_OK);
}

void
on_gnunet_chat_file_upload_step(void *cls,
                                struct GNUNET_CHAT_File *file,
                                uint64_t completed,
                                uint64_t size)
{
  struct GNUNET_CHAT_Handle *handle = (struct GNUNET_CHAT_Handle*) cls;

  ck_assert_ptr_nonnull(handle);
  ck_assert_ptr_nonnull(file);
  ck_assert_uint_le(completed, size);

  uint64_t check_size = GNUNET_CHAT_file_get_size(file);

  ck_assert_uint_eq(size, check_size);

  if (GNUNET_YES == GNUNET_CHAT_file_is_uploading(file))
    return;

  ck_assert_uint_eq(completed, size);

  uri = GNUNET_CHAT_file_get_uri(file);

  ck_assert_ptr_nonnull(uri);

  task = GNUNET_SCHEDULER_add_now(
    on_gnunet_chat_file_upload_complete,
    handle
  );
}

enum GNUNET_GenericReturnValue
on_gnunet_chat_file_upload_msg(void *cls,
                               struct GNUNET_CHAT_Context *context,
                               struct GNUNET_CHAT_Message *message)
{
  static unsigned int file_stage = 0;
  static char *filename = NULL;

  struct GNUNET_CHAT_Handle *handle = *(
      (struct GNUNET_CHAT_Handle**) cls
  );

  ck_assert_ptr_nonnull(handle);
  ck_assert_ptr_nonnull(message);

  struct GNUNET_CHAT_Account *account;
  struct GNUNET_CHAT_File *file;

  ck_assert_ptr_null(uri);
  ck_assert_ptr_null(task);

  switch (GNUNET_CHAT_message_get_kind(message))
  {
    case GNUNET_CHAT_KIND_WARNING:
      ck_abort_msg("%s\n", GNUNET_CHAT_message_get_text(message));
      break;
    case GNUNET_CHAT_KIND_REFRESH:
      ck_assert_ptr_null(context);

      if (file_stage == 0)
      {
        account = GNUNET_CHAT_find_account(handle, TEST_UPLOAD_ID);

        ck_assert_ptr_nonnull(account);

        GNUNET_CHAT_connect(
          handle,
          account,
          TEST_UPLOAD_SECRET,
          strlen(TEST_UPLOAD_SECRET)
        );

        file_stage = 1;
      }

      break;
    case GNUNET_CHAT_KIND_LOGIN:
      ck_assert_ptr_null(context);
      ck_assert_uint_eq(file_stage, 1);

      ck_assert_ptr_null(filename);

      filename = GNUNET_DISK_mktemp(TEST_UPLOAD_FILENAME);

      ck_assert_ptr_nonnull(filename);

      file = GNUNET_CHAT_upload_file(
        handle,
        filename,
        on_gnunet_chat_file_upload_step,
        handle
      );

      ck_assert_ptr_nonnull(file);

      file_stage = 2;
      break;
    case GNUNET_CHAT_KIND_LOGOUT:
      ck_assert_ptr_null(context);
      ck_assert_ptr_nonnull(filename);
      ck_assert_uint_eq(file_stage, 2);

      GNUNET_free(filename);
      filename = NULL;

      GNUNET_CHAT_stop(handle);
      break;
    default:
      ck_abort();
      break;
  }

  return GNUNET_YES;
}

REQUIRE_GNUNET_CHAT_ACCOUNT(gnunet_chat_file_upload, TEST_UPLOAD_ID)

void
call_gnunet_chat_file_upload(const struct GNUNET_CONFIGURATION_Handle *cfg)
{
  static struct GNUNET_CHAT_Handle *handle = NULL;
  handle = GNUNET_CHAT_start(cfg, on_gnunet_chat_file_upload_msg, &handle);

  ck_assert_ptr_nonnull(handle);
}

CREATE_GNUNET_TEST(test_gnunet_chat_file_upload, gnunet_chat_file_upload)

START_SUITE(handle_suite, "File")
ADD_TEST_TO_SUITE(test_gnunet_chat_file_upload, "Upload")
END_SUITE

MAIN_SUITE(handle_suite, CK_NORMAL)
