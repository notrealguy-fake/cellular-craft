#include "account.h"

#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>

/* Test username validation */
void test_validate_username(void)
{
    /* Valid usernames */
    assert(account_validate_username("Player") == true);
    assert(account_validate_username("player123") == true);
    assert(account_validate_username("PLAYER") == true);
    assert(account_validate_username("Player_123") == true);
    assert(account_validate_username("_") == true);
    assert(account_validate_username("a") == true);
    assert(account_validate_username("abcdefghijklmnop") == true);  /* 16 chars */

    /* Invalid usernames */
    assert(account_validate_username("") == false);                 /* Empty */
    assert(account_validate_username("abcdefghijklmnopq") == false); /* 17 chars */
    assert(account_validate_username("player@") == false);           /* Special char */
    assert(account_validate_username("player-name") == false);       /* Hyphen */
    assert(account_validate_username("player name") == false);       /* Space */
    assert(account_validate_username("pl\u00e9yer") == false);       /* Non-ASCII */
    assert(account_validate_username(NULL) == false);                /* NULL */

    printf("test_validate_username passed\n");
}

/* Test offline UUID computation */
void test_compute_offline_uuid(void)
{
    char uuid[ACCOUNT_UUID_BUF_SIZE];

    /* Test known Minecraft offline UUIDs */
    /* "Notch" -> UUID from "OfflinePlayer:Notch" */
    assert(account_compute_offline_uuid("Notch", uuid) == 0);
    assert(strlen(uuid) == ACCOUNT_UUID_STR_LEN);
    /* Version byte (index 14) should be '3' for UUID v3 */
    assert(uuid[14] == '3');
    /* Variant byte (index 19) should be 8, 9, a, or b */
    assert(uuid[19] == '8' || uuid[19] == '9' || uuid[19] == 'a' || uuid[19] == 'b');
    printf("Notch UUID: %s\n", uuid);

    /* "Player" */
    assert(account_compute_offline_uuid("Player", uuid) == 0);
    assert(uuid[14] == '3');
    printf("Player UUID: %s\n", uuid);

    /* Deterministic: same username -> same UUID */
    char uuid2[ACCOUNT_UUID_BUF_SIZE];
    assert(account_compute_offline_uuid("TestUser", uuid) == 0);
    assert(account_compute_offline_uuid("TestUser", uuid2) == 0);
    assert(strcmp(uuid, uuid2) == 0);

    /* Different usernames -> different UUIDs */
    assert(account_compute_offline_uuid("UserA", uuid) == 0);
    assert(account_compute_offline_uuid("UserB", uuid2) == 0);
    assert(strcmp(uuid, uuid2) != 0);

    /* Invalid usernames fail */
    assert(account_compute_offline_uuid("", uuid) != 0);
    assert(account_compute_offline_uuid("toolongusername123", uuid) != 0);
    assert(account_compute_offline_uuid("invalid@", uuid) != 0);
    assert(account_compute_offline_uuid(NULL, uuid) != 0);
    assert(account_compute_offline_uuid("Test", NULL) != 0);

    printf("test_compute_offline_uuid passed\n");
}

/* Test account store create/destroy */
void test_store_create_destroy(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 8 };

    assert(account_store_create(&config, &store) == 0);
    assert(store != NULL);
    assert(account_store_count(store) == 0);
    assert(account_store_capacity(store) == 8);

    account_store_destroy(store);
    account_store_destroy(NULL);  /* Should not crash */

    printf("test_store_create_destroy passed\n");
}

/* Test account store add/find */
void test_store_add_find(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };
    Account acc;

    assert(account_store_create(&config, &store) == 0);

    /* Add first account */
    assert(account_store_add(store, "Player1", &acc) == 0);
    assert(strcmp(acc.username, "Player1") == 0);
    assert(strlen(acc.uuid) == ACCOUNT_UUID_STR_LEN);
    assert(acc.is_active == true);
    assert(account_store_count(store) == 1);

    /* Add second account - first should become inactive */
    assert(account_store_add(store, "Player2", &acc) == 0);
    assert(acc.is_active == true);
    assert(account_store_count(store) == 2);

    /* Find first account - should be inactive now */
    assert(account_store_find(store, "Player1", &acc) == 0);
    assert(acc.is_active == false);

    /* Find second account - should be active */
    assert(account_store_find(store, "Player2", &acc) == 0);
    assert(acc.is_active == true);

    /* Duplicate username updates UUID (same) and sets active */
    assert(account_store_add(store, "Player1", &acc) == 0);
    assert(acc.is_active == true);
    assert(account_store_count(store) == 2);  /* Count unchanged */

    /* Find Player2 - should now be inactive */
    assert(account_store_find(store, "Player2", &acc) == 0);
    assert(acc.is_active == false);

    /* Invalid username rejected */
    assert(account_store_add(store, "invalid@", &acc) != 0);
    assert(account_store_add(store, "", &acc) != 0);
    assert(account_store_add(store, "toolongusername123", &acc) != 0);

    account_store_destroy(store);
    printf("test_store_add_find passed\n");
}

/* Test account store remove */
void test_store_remove(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };
    Account acc;

    assert(account_store_create(&config, &store) == 0);

    assert(account_store_add(store, "Player1", NULL) == 0);
    assert(account_store_add(store, "Player2", NULL) == 0);  /* Active */
    assert(account_store_add(store, "Player3", NULL) == 0);

    assert(account_store_count(store) == 3);

    /* Remove middle account (Player2 was active) */
    assert(account_store_remove(store, "Player2") == 0);
    assert(account_store_count(store) == 2);

    /* Player1 should now be active (first remaining) */
    assert(account_store_get_active(store, &acc) == 0);
    assert(strcmp(acc.username, "Player1") == 0);
    assert(acc.is_active == true);

    /* Remove non-existent */
    assert(account_store_remove(store, "NonExistent") != 0);

    account_store_destroy(store);
    printf("test_store_remove passed\n");
}

/* Test account store active management */
void test_store_active(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };
    Account acc;

    assert(account_store_create(&config, &store) == 0);

    assert(account_store_add(store, "Player1", NULL) == 0);
    assert(account_store_add(store, "Player2", NULL) == 0);
    assert(account_store_add(store, "Player3", NULL) == 0);

    /* Player3 is active */
    assert(account_store_get_active(store, &acc) == 0);
    assert(strcmp(acc.username, "Player3") == 0);

    /* Set Player1 as active */
    assert(account_store_set_active(store, "Player1") == 0);
    assert(account_store_get_active(store, &acc) == 0);
    assert(strcmp(acc.username, "Player1") == 0);
    assert(acc.is_active == true);

    /* Player2 and Player3 should be inactive */
    assert(account_store_find(store, "Player2", &acc) == 0);
    assert(acc.is_active == false);
    assert(account_store_find(store, "Player3", &acc) == 0);
    assert(acc.is_active == false);

    /* Set active non-existent fails */
    assert(account_store_set_active(store, "NonExistent") != 0);

    account_store_destroy(store);
    printf("test_store_active passed\n");
}

/* Callback for iteration test */
static int iterate_callback_continue(const Account* acc, void* user_data)
{
    int* c = (int*)user_data;
    (*c)++;
    printf("  Iterated: %s (active=%d)\n", acc->username, acc->is_active);
    return 0;  /* Continue */
}

static int iterate_callback_stop_at_two(const Account* acc, void* user_data)
{
    int* c = (int*)user_data;
    (*c)++;
    return (*c >= 2) ? 1 : 0;  /* Stop after 2 */
}

/* Test account store iterate */
void test_store_iterate(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };

    assert(account_store_create(&config, &store) == 0);

    assert(account_store_add(store, "Player1", NULL) == 0);
    assert(account_store_add(store, "Player2", NULL) == 0);
    assert(account_store_add(store, "Player3", NULL) == 0);

    int count = 0;
    int result = account_store_iterate(store, iterate_callback_continue, &count);

    assert(result == 0);
    assert(count == 3);

    /* Test early termination */
    count = 0;
    result = account_store_iterate(store, iterate_callback_stop_at_two, &count);

    assert(result == 1);
    assert(count == 2);

    account_store_destroy(store);
    printf("test_store_iterate passed\n");
}

/* Test store full behavior */
void test_store_full(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 2 };

    assert(account_store_create(&config, &store) == 0);

    assert(account_store_add(store, "Player1", NULL) == 0);
    assert(account_store_add(store, "Player2", NULL) == 0);
    assert(account_store_count(store) == 2);

    /* Third add should fail */
    assert(account_store_add(store, "Player3", NULL) != 0);
    assert(account_store_count(store) == 2);

    account_store_destroy(store);
    printf("test_store_full passed\n");
}

/* Test UUID format compliance */
void test_uuid_format(void)
{
    char uuid[ACCOUNT_UUID_BUF_SIZE];

    assert(account_compute_offline_uuid("Test", uuid) == 0);

    /* Check format: xxxxxxxx-xxxx-3xxx-yxxx-xxxxxxxxxxxx */
    assert(uuid[8] == '-');
    assert(uuid[13] == '-');
    assert(uuid[18] == '-');
    assert(uuid[23] == '-');
    assert(strlen(uuid) == 36);

    /* Version 3: byte 6 (chars 14-15) high nibble = 3 */
    assert(uuid[14] == '3');

    /* Variant RFC 4122: byte 8 (chars 19-20) high bits = 10 */
    assert(uuid[19] == '8' || uuid[19] == '9' || uuid[19] == 'a' || uuid[19] == 'b');

    /* All chars should be hex digits or hyphens */
    for (int i = 0; i < 36; i++) {
        char c = uuid[i];
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            assert(c == '-');
        } else {
            assert((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
        }
    }

    printf("test_uuid_format passed\n");
}

/* Test account store save/load */
void test_store_save_load(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 8 };
    Account acc;
    const char* test_file = "test_accounts.db";

    /* Clean up any existing test file */
    account_store_save_delete(test_file);

    assert(account_store_create(&config, &store) == 0);

    /* Add some accounts */
    assert(account_store_add(store, "Player1", NULL) == 0);
    assert(account_store_add(store, "Player2", NULL) == 0);
    assert(account_store_add(store, "Player3", NULL) == 0);  /* Active */

    assert(account_store_count(store) == 3);

    /* Save to disk */
    assert(account_store_save(store, test_file) == 0);
    assert(account_store_save_exists(test_file) == true);

    /* Destroy and recreate store */
    account_store_destroy(store);
    store = NULL;

    assert(account_store_create(&config, &store) == 0);
    assert(account_store_count(store) == 0);

    /* Load from disk */
    assert(account_store_load(store, test_file) == 0);
    assert(account_store_count(store) == 3);

    /* Verify accounts loaded correctly */
    assert(account_store_find(store, "Player1", &acc) == 0);
    assert(strcmp(acc.username, "Player1") == 0);
    assert(acc.is_active == false);

    assert(account_store_find(store, "Player2", &acc) == 0);
    assert(acc.is_active == false);

    assert(account_store_find(store, "Player3", &acc) == 0);
    assert(acc.is_active == true);  /* Player3 was active */

    /* Verify UUIDs match */
    char expected_uuid[ACCOUNT_UUID_BUF_SIZE];
    account_compute_offline_uuid("Player1", expected_uuid);
    assert(account_store_find(store, "Player1", &acc) == 0);
    assert(strcmp(acc.uuid, expected_uuid) == 0);

    /* Clean up */
    account_store_destroy(store);
    account_store_save_delete(test_file);

    printf("test_store_save_load passed\n");
}

/* Test save/load with non-existent file */
void test_store_load_nonexistent(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };

    assert(account_store_create(&config, &store) == 0);
    assert(account_store_load(store, "nonexistent.db") != 0);
    assert(account_store_count(store) == 0);

    account_store_destroy(store);
    printf("test_store_load_nonexistent passed\n");
}

/* Test save/load preserves active account correctly */
void test_store_save_load_active(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };
    Account acc;
    const char* test_file = "test_active.db";

    account_store_save_delete(test_file);

    assert(account_store_create(&config, &store) == 0);

    assert(account_store_add(store, "UserA", NULL) == 0);
    assert(account_store_add(store, "UserB", NULL) == 0);
    assert(account_store_set_active(store, "UserA") == 0);  /* Make UserA active */

    assert(account_store_save(store, test_file) == 0);

    account_store_destroy(store);
    store = NULL;

    assert(account_store_create(&config, &store) == 0);
    assert(account_store_load(store, test_file) == 0);

    assert(account_store_get_active(store, &acc) == 0);
    assert(strcmp(acc.username, "UserA") == 0);
    assert(acc.is_active == true);

    assert(account_store_find(store, "UserB", &acc) == 0);
    assert(acc.is_active == false);

    account_store_destroy(store);
    account_store_save_delete(test_file);

    printf("test_store_save_load_active passed\n");
}

/* Test atomic write (temp file + rename) */
void test_store_atomic_write(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };
    const char* test_file = "test_atomic.db";

    account_store_save_delete(test_file);

    assert(account_store_create(&config, &store) == 0);
    assert(account_store_add(store, "TestUser", NULL) == 0);
    assert(account_store_save(store, test_file) == 0);

    /* Verify temp file doesn't exist after successful save */
    char tmp_path[1024];
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", test_file);
    assert(account_store_save_exists(tmp_path) == false);

    account_store_destroy(store);
    account_store_save_delete(test_file);

    printf("test_store_atomic_write passed\n");
}

/* Test save with full store */
void test_store_save_full(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 2 };
    const char* test_file = "test_full.db";

    account_store_save_delete(test_file);

    assert(account_store_create(&config, &store) == 0);
    assert(account_store_add(store, "User1", NULL) == 0);
    assert(account_store_add(store, "User2", NULL) == 0);
    assert(account_store_save(store, test_file) == 0);

    account_store_destroy(store);
    store = NULL;

    assert(account_store_create(&config, &store) == 0);
    assert(account_store_load(store, test_file) == 0);
    assert(account_store_count(store) == 2);

    account_store_destroy(store);
    account_store_save_delete(test_file);

    printf("test_store_save_full passed\n");
}

/* Test save/load with capacity mismatch (load into smaller store) */
void test_store_load_capacity_mismatch(void)
{
    AccountStore* store = NULL;
    AccountStoreConfig config = { .max_accounts = 4 };
    const char* test_file = "test_capacity.db";

    account_store_save_delete(test_file);

    /* Create store with 4 capacity, add 3 accounts */
    assert(account_store_create(&config, &store) == 0);
    assert(account_store_add(store, "User1", NULL) == 0);
    assert(account_store_add(store, "User2", NULL) == 0);
    assert(account_store_add(store, "User3", NULL) == 0);
    assert(account_store_save(store, test_file) == 0);

    account_store_destroy(store);

    /* Try to load into store with capacity 2 - should fail */
    AccountStoreConfig small_config = { .max_accounts = 2 };
    assert(account_store_create(&small_config, &store) == 0);
    assert(account_store_load(store, test_file) != 0);  /* Should fail */

    account_store_destroy(store);
    account_store_save_delete(test_file);

    printf("test_store_load_capacity_mismatch passed\n");
}

int main(void)
{
    test_validate_username();
    test_compute_offline_uuid();
    test_store_create_destroy();
    test_store_add_find();
    test_store_remove();
    test_store_active();
    test_store_iterate();
    test_store_full();
    test_uuid_format();
    test_store_save_load();
    test_store_load_nonexistent();
    test_store_save_load_active();
    test_store_atomic_write();
    test_store_save_full();
    test_store_load_capacity_mismatch();

    printf("\nAll account tests passed!\n");
    return 0;
}