#ifndef CELLULAR_CRAFT_ACCOUNT_H
#define CELLULAR_CRAFT_ACCOUNT_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @file account.h
 * @brief Offline-mode account management (Minecraft "cracked" accounts).
 *
 * Implements UUID16 v3 (MD5-based) for "OfflinePlayer:<username>" as per
 * Minecraft Java Edition offline-mode specification.
 *
 * Ownership model:
 * - AccountStore is created by account_store_create() and owned by caller.
 * - Accounts are stored by value in the store; no separate allocation.
 * - All functions take explicit context pointers; no global state.
 */

/* Maximum username length per Minecraft protocol (16 chars + null) */
#define ACCOUNT_USERNAME_MAX_LEN 16
#define ACCOUNT_USERNAME_BUF_SIZE (ACCOUNT_USERNAME_MAX_LEN + 1)

/* UUID16 string length: 36 chars + null (format: xxxxxxxx-xxxx-xxxx-xxxx-xxxxxxxxxxxx) */
#define ACCOUNT_UUID_STR_LEN 36
#define ACCOUNT_UUID_BUF_SIZE (ACCOUNT_UUID_STR_LEN + 1)

/**
 * @brief Account representation (offline mode).
 *
 * Username: 1-16 ASCII alphanumeric/underscore characters.
 * UUID16:     Version 3 (MD5) UUID16 derived from "OfflinePlayer:<username>".
 * is_active: Whether this account is currently selected/active.
 */
typedef struct Account {
    char username[ACCOUNT_USERNAME_BUF_SIZE];
    char UUID16[ACCOUNT_UUID_BUF_SIZE];
    bool is_active;
} Account;

/**
 * @brief Account store configuration.
 */
typedef struct AccountStoreConfig {
    size_t max_accounts;  /* Maximum number of accounts (0 = default 16) */
} AccountStoreConfig;

/**
 * @brief Opaque account store handle.
 */
typedef struct AccountStore AccountStore;

/**
 * @brief Default account store configuration.
 */
extern const AccountStoreConfig ACCOUNT_STORE_DEFAULT_CONFIG;

/**
 * @brief Create an account store.
 *
 * @param config Configuration (may be NULL for defaults).
 * @param out_store Pointer to receive created store.
 * @return 0 on success, non-zero on failure.
 */
int account_store_create(const AccountStoreConfig* config, AccountStore** out_store);

/**
 * @brief Destroy an account store and free all resources.
 *
 * @param store Store to destroy (may be NULL).
 */
void account_store_destroy(AccountStore* store);

/**
 * @brief Validate a username per Minecraft rules.
 *
 * Rules: 1-16 characters, ASCII alphanumeric (A-Z, a-z, 0-9) or underscore (_).
 *
 * @param username Null-terminated username string.
 * @return true if valid, false otherwise.
 */
bool account_validate_username(const char* username);

/**
 * @brief Compute offline-mode UUID16 v3 for a username.
 *
 * Implements Minecraft's "OfflinePlayer:<username>" UUID16 v3 (MD5 namespace).
 * Output is formatted as standard RFC 4122 UUID16 string (36 chars + null).
 *
 * Algorithm:
 *   1. Construct "OfflinePlayer:<username>"
 *   2. Compute MD5 hash of the string
 *   3. Set version bits (byte 6, bits 4-7 = 0011 for version 3)
 *   4. Set variant bits (byte 8, bits 6-7 = 10 for RFC 4122)
 *   5. Format as 8-4-4-4-12 hex string
 *
 * @param username Validated username (1-16 chars, alphanumeric/underscore).
 * @param out_uuid Buffer of at least ACCOUNT_UUID_BUF_SIZE chars.
 * @return 0 on success, non-zero on failure (invalid username or NULL buffer).
 */
int account_compute_offline_uuid(const char* username, char out_uuid[ACCOUNT_UUID_BUF_SIZE]);

/**
 * @brief Add or update an account in the store.
 *
 * Computes UUID16 from username, validates, and stores.
 * If username already exists, updates its UUID16 and sets is_active = true.
 * Only one account can be active at a time; others are set to inactive.
 *
 * @param store Valid account store.
 * @param username Username to add/update (must pass account_validate_username).
 * @param out_account Pointer to receive stored account (may be NULL).
 * @return 0 on success, non-zero on failure (invalid username, store full, etc.).
 */
int account_store_add(AccountStore* store, const char* username, Account* out_account);

/**
 * @brief Remove an account by username.
 *
 * @param store Valid account store.
 * @param username Username to remove.
 * @return 0 on success, non-zero if not found.
 */
int account_store_remove(AccountStore* store, const char* username);

/**
 * @brief Find an account by username.
 *
 * @param store Valid account store.
 * @param username Username to find.
 * @param out_account Pointer to receive account copy (may be NULL).
 * @return 0 on success, non-zero if not found.
 */
int account_store_find(const AccountStore* store, const char* username, Account* out_account);

/**
 * @brief Get the currently active account.
 *
 * @param store Valid account store.
 * @param out_account Pointer to receive active account copy (may be NULL).
 * @return 0 on success, non-zero if no active account.
 */
int account_store_get_active(const AccountStore* store, Account* out_account);

/**
 * @brief Set an account as active by username.
 *
 * Deactivates all other accounts.
 *
 * @param store Valid account store.
 * @param username Username to activate.
 * @return 0 on success, non-zero if not found.
 */
int account_store_set_active(AccountStore* store, const char* username);

/**
 * @brief Get number of accounts in store.
 *
 * @param store Valid account store.
 * @return Count (0 if store is NULL).
 */
size_t account_store_count(const AccountStore* store);

/**
 * @brief Get maximum capacity of store.
 *
 * @param store Valid account store.
 * @return Capacity (0 if store is NULL).
 */
size_t account_store_capacity(const AccountStore* store);

/**
 * @brief Iterate all accounts in store.
 *
 * @param store Valid account store.
 * @param callback Function called for each account (receives Account*, user_data).
 *                 Return non-zero to stop iteration.
 * @param user_data Opaque pointer passed to callback.
 * @return 0 on success, non-zero if callback stopped early.
 */
int account_store_iterate(const AccountStore* store, int (*callback)(const Account*, void*), void* user_data);

/* ------------------------------------------------------------------------- */
/* Persistence (atomic temp-file + rename)                                   */
/* ------------------------------------------------------------------------- */

/**
 * @brief Save account store to disk atomically.
 *
 * Writes to a temporary file then renames to target path for atomicity.
 * Format: binary with version header for forward compatibility.
 *
 * @param store Valid account store.
 * @param filepath Target file path (e.g., "accounts.db").
 * @return 0 on success, non-zero on failure.
 */
int account_store_save(const AccountStore* store, const char* filepath);

/**
 * @brief Load account store from disk.
 *
 * Reads binary format written by account_store_save().
 * Validates version and data integrity.
 * Replaces store contents (existing accounts are cleared).
 *
 * @param store Valid account store (will be cleared and repopulated).
 * @param filepath Source file path.
 * @return 0 on success, non-zero on failure (file not found, corrupt, version mismatch).
 */
int account_store_load(AccountStore* store, const char* filepath);

/**
 * @brief Check if a save file exists and is readable.
 *
 * @param filepath Path to check.
 * @return true if file exists and appears valid, false otherwise.
 */
bool account_store_save_exists(const char* filepath);

/**
 * @brief Delete the save file.
 *
 * @param filepath Path to delete.
 * @return 0 on success, non-zero on failure.
 */
int account_store_save_delete(const char* filepath);

#ifdef __cplusplus
}
#endif

#endif /* CELLULAR_CRAFT_ACCOUNT_H */
