/***************************************************************
 * Name:      hhsm_store_internal.h
 * Purpose:   声明hhsm持久化格式与加密封装内部辅助
 * Author:    HYH (hyhsystem.cn)
 * Created:   2026-12-20
 * Copyright: HYH (hyhsystem.cn)
 * License:   MIT
 **************************************************************/
#ifndef __HHSM_STORE_INTERNAL_H__
#define __HHSM_STORE_INTERNAL_H__
#include "hhsm_object_internal.h"

#define HHSM_PERSIST_FORMAT_VERSION         (1U)
#define HHSM_PERSIST_HEADER_SIZE            (64U)
#define HHSM_PERSIST_AAD_SIZE               (HHSM_PERSIST_HEADER_SIZE + HHSM_SOFT_PERSIST_SALT_LENGTH + HHSM_SOFT_PERSIST_NONCE_LENGTH)
#define HHSM_PERSIST_BLOB_OVERHEAD          (HHSM_PERSIST_HEADER_SIZE + HHSM_SOFT_PERSIST_SALT_LENGTH + \
                                             HHSM_SOFT_PERSIST_NONCE_LENGTH + HHSM_SOFT_PERSIST_TAG_LENGTH)
#define HHSM_PERSIST_RECORD_MAGIC           "HHSPR001"
#define HHSM_PERSIST_BACKUP_MAGIC           "HHSMBK01"
#define HHSM_PERSIST_BACKUP_SNAPSHOT_MAGIC  "HHSMSNP1"
#ifndef HHSM_PERSIST_MAX_PLAINTEXT_BYTES
#define HHSM_PERSIST_MAX_PLAINTEXT_BYTES    (4U*1024U*1024U)
#endif

typedef struct hhsm_persist_header
{
    uint32_t version;
    uint32_t flags;
    uint64_t slot_id;
    uint64_t token_id;
    uint64_t store_generation;
    uint64_t token_generation;
    uint32_t kdf_iterations;
    uint32_t salt_length;
    uint32_t nonce_length;
    uint32_t plaintext_length;
} hhsm_persist_header_t;

size_t hhsm_persist_blob_size(size_t plaintext_length);
hhsm_error_t hhsm_persist_derive_key(const uint8_t *passphrase,size_t passphrase_length,
                                     const uint8_t *salt,size_t salt_length,uint32_t iterations,
                                     uint8_t key[32]);
hhsm_error_t hhsm_persist_seal(const uint8_t magic[8],uint32_t flags,uint64_t slot_id,uint64_t token_id,
                               uint64_t store_generation,uint64_t token_generation,
                               uint32_t kdf_iterations,const uint8_t salt[HHSM_SOFT_PERSIST_SALT_LENGTH],
                               const uint8_t key[32],const uint8_t *plaintext,size_t plaintext_length,
                               uint8_t *output,size_t output_capacity,size_t *output_length);
hhsm_error_t hhsm_persist_parse(const uint8_t magic[8],uint32_t expected_version,
                                const uint8_t *input,size_t input_length,
                                hhsm_persist_header_t *header,
                                const uint8_t **salt,const uint8_t **nonce,
                                const uint8_t **ciphertext,const uint8_t **tag);
hhsm_error_t hhsm_persist_open(const uint8_t *input,size_t input_length,
                               const hhsm_persist_header_t *header,const uint8_t *salt,
                               const uint8_t *nonce,const uint8_t *ciphertext,const uint8_t *tag,
                               const uint8_t key[32],uint8_t *plaintext,size_t plaintext_capacity);

/* 持久化快照通用写入/读取辅助，小端编码。 */
typedef struct hhsm_writer
{
    uint8_t *buffer;
    size_t capacity;
    size_t offset;
    bool overflow;
} hhsm_writer_t;

typedef struct hhsm_reader
{
    const uint8_t *buffer;
    size_t length;
    size_t offset;
    bool overflow;
} hhsm_reader_t;

void hhsm_writer_init(hhsm_writer_t *writer,uint8_t *buffer,size_t capacity);
void hhsm_writer_u8(hhsm_writer_t *writer,uint8_t value);
void hhsm_writer_u32(hhsm_writer_t *writer,uint32_t value);
void hhsm_writer_u64(hhsm_writer_t *writer,uint64_t value);
void hhsm_writer_bytes(hhsm_writer_t *writer,const uint8_t *data,size_t length);
void hhsm_reader_init(hhsm_reader_t *reader,const uint8_t *buffer,size_t length);
bool hhsm_reader_u8(hhsm_reader_t *reader,uint8_t *value);
bool hhsm_reader_u32(hhsm_reader_t *reader,uint32_t *value);
bool hhsm_reader_u64(hhsm_reader_t *reader,uint64_t *value);
bool hhsm_reader_bytes(hhsm_reader_t *reader,uint8_t *output,size_t length);

#endif // __HHSM_STORE_INTERNAL_H__
