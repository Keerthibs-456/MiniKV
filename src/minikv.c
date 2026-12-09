#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define HASH_SIZE 101
#define CAPACITY 100
#define KEY_SIZE 50
#define VALUE_SIZE 100
#define OTP_TTL 120
#define DB_FILE "minikv.db"

/* ================= DATA STRUCTURES ================= */

typedef struct Node {
    char key[KEY_SIZE];
    char value[VALUE_SIZE];

    time_t expiry;

    struct Node *hashNext;
    struct Node *prev;
    struct Node *next;
} Node;

typedef struct {
    Node *table[HASH_SIZE];

    Node *head;
    Node *tail;

    int count;

    unsigned long hits;
    unsigned long misses;
    unsigned long evictions;
    unsigned long expired;
} MiniKV;

MiniKV db = {0};

/* ================= HASH TABLE ================= */

unsigned int hashFunction(const char *key) {
    unsigned int hash = 0;

    while (*key)
        hash = (hash * 31 + (unsigned char)*key++) % HASH_SIZE;

    return hash;
}

Node *findNode(const char *key) {
    unsigned int index = hashFunction(key);

    Node *temp = db.table[index];

    while (temp != NULL) {
        if (strcmp(temp->key, key) == 0)
            return temp;

        temp = temp->hashNext;
    }

    return NULL;
}

/* ================= LRU MANAGEMENT ================= */

void detachLRU(Node *node) {

    if (node->prev)
        node->prev->next = node->next;
    else
        db.head = node->next;

    if (node->next)
        node->next->prev = node->prev;
    else
        db.tail = node->prev;

    node->prev = NULL;
    node->next = NULL;
}

void moveToFront(Node *node) {

    if (db.head == node)
        return;

    if (node->prev || node->next || db.tail == node)
        detachLRU(node);

    node->prev = NULL;
    node->next = db.head;

    if (db.head)
        db.head->prev = node;

    db.head = node;

    if (db.tail == NULL)
        db.tail = node;
}

/* ================= NODE DELETION ================= */

void removeNode(Node *node) {

    unsigned int index = hashFunction(node->key);

    Node **ptr = &db.table[index];

    while (*ptr && *ptr != node)
        ptr = &(*ptr)->hashNext;

    if (*ptr == node)
        *ptr = node->hashNext;

    detachLRU(node);

    free(node);
    db.count--;
}

/* ================= TTL MANAGEMENT ================= */

void purgeExpired(void) {

    time_t now = time(NULL);

    Node *temp = db.head;

    while (temp != NULL) {

        Node *next = temp->next;

        if (temp->expiry != 0 && temp->expiry <= now) {

            printf("Expired: %s\n", temp->key);

            removeNode(temp);
            db.expired++;
        }

        temp = next;
    }
}

void kvExpire(const char *key, int ttl) {

    purgeExpired();

    Node *node = findNode(key);

    if (!node) {
        printf("Key not found!\n");
        return;
    }

    node->expiry = ttl == 0 ? 0 : time(NULL) + ttl;

    printf("TTL updated successfully!\n");
}

void kvTTL(const char *key) {

    purgeExpired();

    Node *node = findNode(key);

    if (!node) {
        printf("Key not found or expired!\n");
    }
    else if (node->expiry == 0) {
        printf("No expiration set.\n");
    }
    else {
        printf("Remaining TTL: %lld seconds\n",
               (long long)(node->expiry - time(NULL)));
    }
}

/* ================= CORE KEY-VALUE ENGINE ================= */

int kvSet(const char *key, const char *value, int ttl) {

    if (!key || !value ||
        strlen(key) == 0 ||
        strlen(key) >= KEY_SIZE ||
        strlen(value) >= VALUE_SIZE ||
        ttl < 0) {

        printf("Invalid key, value or TTL!\n");
        return 0;
    }

    purgeExpired();

    Node *node = findNode(key);

    /* Update existing entry */

    if (node != NULL) {

        snprintf(node->value, VALUE_SIZE, "%s", value);

        node->expiry = ttl == 0 ? 0 : time(NULL) + ttl;

        moveToFront(node);

        printf("Key updated successfully!\n");
        return 1;
    }

    /* LRU eviction */

    if (db.count >= CAPACITY) {

        Node *victim = db.tail;

        if (victim) {

            printf("LRU eviction: %s\n", victim->key);

            removeNode(victim);
            db.evictions++;
        }
    }

    node = calloc(1, sizeof(Node));

    if (!node) {
        printf("Memory allocation failed!\n");
        return 0;
    }

    snprintf(node->key, KEY_SIZE, "%s", key);
    snprintf(node->value, VALUE_SIZE, "%s", value);

    node->expiry = ttl == 0 ? 0 : time(NULL) + ttl;

    /* Insert into hash table */

    unsigned int index = hashFunction(key);

    node->hashNext = db.table[index];
    db.table[index] = node;

    /* Insert into LRU list */

    moveToFront(node);

    db.count++;

    printf("Key inserted successfully!\n");

    return 1;
}

char *kvGet(const char *key) {

    purgeExpired();

    Node *node = findNode(key);

    if (!node) {

        db.misses++;

        printf("Cache MISS!\n");
        return NULL;
    }

    db.hits++;

    moveToFront(node);

    printf("Cache HIT!\n");

    return node->value;
}

void kvDelete(const char *key) {

    purgeExpired();

    Node *node = findNode(key);

    if (!node) {
        printf("Key not found!\n");
        return;
    }

    removeNode(node);

    printf("Entry deleted successfully!\n");
}

/* ================= DISPLAY ================= */

void kvKeys(void) {

    purgeExpired();

    Node *temp = db.head;

    printf("\n--- Active Cache Entries ---\n");

    while (temp) {

        printf("%s = %s\n", temp->key, temp->value);

        temp = temp->next;
    }

    printf("Total entries: %d\n", db.count);
}

void kvStats(void) {

    purgeExpired();

    printf("\n========== CACHE STATISTICS ==========\n");

    printf("Current entries : %d / %d\n", db.count, CAPACITY);
    printf("Cache hits      : %lu\n", db.hits);
    printf("Cache misses    : %lu\n", db.misses);
    printf("LRU evictions   : %lu\n", db.evictions);
    printf("Expired entries : %lu\n", db.expired);

    printf("======================================\n");
}

/* ================= PERSISTENCE ================= */

int isOTPKey(const char *key) {
    return strncmp(key, "otp_", 4) == 0;
}

void kvSave(void) {

    purgeExpired();

    FILE *fp = fopen(DB_FILE, "w");

    if (!fp) {
        printf("Unable to save database!\n");
        return;
    }

    Node *temp = db.head;

    while (temp) {

        /* OTPs must not be persisted */

        if (!isOTPKey(temp->key)) {

            fprintf(fp, "%s %s %lld\n",
                    temp->key,
                    temp->value,
                    (long long)temp->expiry);
        }

        temp = temp->next;
    }

    fclose(fp);

    printf("Database saved successfully!\n");
}

void kvLoad(void) {

    FILE *fp = fopen(DB_FILE, "r");

    if (!fp) {
        printf("No previous database found.\n");
        return;
    }

    char key[KEY_SIZE];
    char value[VALUE_SIZE];

    long long expiry;

    while (fscanf(fp, "%49s %99s %lld",
                  key, value, &expiry) == 3) {

        if (isOTPKey(key))
            continue;

        long long remaining =
            expiry == 0 ? 0 :
            expiry - (long long)time(NULL);

        if (remaining < 0 || remaining > 2147483647LL)
            continue;

        kvSet(key, value, (int)remaining);
    }

    fclose(fp);

    printf("Database loaded successfully!\n");
}

/* ================= OTP APPLICATION ================= */

void generateOTP(char *otp) {

    int number = 100000 + rand() % 900000;

    snprintf(otp, VALUE_SIZE, "%06d", number);
}

void otpApplication(void) {

    char userID[KEY_SIZE];
    char otp[VALUE_SIZE];
    char enteredOTP[VALUE_SIZE];

    char key[KEY_SIZE];

    printf("\nEnter User ID: ");

    if (scanf("%49s", userID) != 1)
        return;

    snprintf(key, KEY_SIZE, "otp_%s", userID);

    generateOTP(otp);

    printf("\nGenerating OTP...\n");

    if (!kvSet(key, otp, OTP_TTL)) {
        printf("Unable to generate OTP.\n");
        return;
    }

    /* Demonstration only */

    printf("Generated OTP: %s\n", otp);
    printf("Valid for %d seconds.\n", OTP_TTL);

    printf("\nEnter OTP: ");

    if (scanf("%99s", enteredOTP) != 1)
        return;

    char *storedOTP = kvGet(key);

    if (storedOTP == NULL) {

        printf("OTP expired or unavailable!\n");
    }
    else if (strcmp(storedOTP, enteredOTP) == 0) {

        printf("OTP verified successfully!\n");

        kvDelete(key);
    }
    else {

        printf("Invalid OTP!\n");
    }
}

/* ================= MENU ================= */

void displayMenu(void) {

    printf("\n========== MiniKV ==========\n");

    printf("1. SET key value [ttl]\n");
    printf("2. GET key\n");
    printf("3. DELETE key\n");
    printf("4. EXPIRE key seconds\n");
    printf("5. TTL key\n");
    printf("6. DISPLAY KEYS\n");
    printf("7. SAVE DATABASE\n");
    printf("8. LOAD DATABASE\n");
    printf("9. CACHE STATISTICS\n");
    printf("10. OTP APPLICATION\n");
    printf("11. EXIT\n");

    printf("============================\n");
}

/* ================= MAIN ================= */

int main(void) {

    srand((unsigned int)time(NULL));

    printf("\n=================================\n");
    printf("       MiniKV STORAGE ENGINE\n");
    printf("=================================\n");

    kvLoad();

    char line[256];

    while (1) {

        char command[20];
        char key[KEY_SIZE];
        char value[VALUE_SIZE];

        int ttl;

        displayMenu();

        printf("\nEnter command: ");

        if (!fgets(line, sizeof(line), stdin))
            break;

        int fields = sscanf(line, "%19s", command);

        if (fields != 1)
            continue;

        if (strcmp(command, "SET") == 0) {

            int n = sscanf(line, "%*s %49s %99s %d",
                           key, value, &ttl);

            if (n < 2 || (n == 3 && ttl < 0)) {
                printf("Usage: SET key value [ttl]\n");
                continue;
            }

            kvSet(key, value, n == 3 ? ttl : 0);
        }

        else if (strcmp(command, "GET") == 0) {

            if (sscanf(line, "%*s %49s", key) == 1) {

                char *result = kvGet(key);

                if (result)
                    printf("Value: %s\n", result);
            }
            else
                printf("Usage: GET key\n");
        }

        else if (strcmp(command, "DELETE") == 0) {

            if (sscanf(line, "%*s %49s", key) == 1)
                kvDelete(key);
            else
                printf("Usage: DELETE key\n");
        }

        else if (strcmp(command, "EXPIRE") == 0) {

            if (sscanf(line, "%*s %49s %d", key, &ttl) == 2
                && ttl >= 0)
                kvExpire(key, ttl);
            else
                printf("Usage: EXPIRE key seconds\n");
        }

        else if (strcmp(command, "TTL") == 0) {

            if (sscanf(line, "%*s %49s", key) == 1)
                kvTTL(key);
            else
                printf("Usage: TTL key\n");
        }

        else if (strcmp(command, "KEYS") == 0) {
            kvKeys();
        }

        else if (strcmp(command, "SAVE") == 0) {
            kvSave();
        }

        else if (strcmp(command, "LOAD") == 0) {
            kvLoad();
        }

        else if (strcmp(command, "STATS") == 0) {
            kvStats();
        }

        else if (strcmp(command, "OTP") == 0) {
            otpApplication();
        }

        else if (strcmp(command, "EXIT") == 0) {

            kvSave();

            printf("MiniKV shutting down...\n");
            break;
        }

        else {
            printf("Invalid command. Try again.\n");
        }
    }

    return 0;
}
