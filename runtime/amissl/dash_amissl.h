/* runtime/amissl/dash_amissl.h: hecho por tools/amissl_doble.py, no se toca a mano. Las funciones de
   AmiSSL que usa el runtime de Dash llaman al sitio de AmiSSL 6 (OpenSSL 4, amissl_v41x.library) o al de
   AmiSSL 5 (OpenSSL 3) según la que abrió _dash_tls_init (_dash_tls_v4). Va después de <proto/amissl.h>. */
#ifndef DASH_AMISSL_H
#define DASH_AMISSL_H

/* (la API de AmiSSL 6.1, la siguiente a la última del SDK 5) */
#define DASH_AMISSL_V41X (AMISSL_V362 + 1)

#undef ASN1_STRING_get0_data
#define ASN1_STRING_get0_data(___x) (_dash_tls_v4 ? LP1(0x4cbc, const unsigned char *, ASN1_STRING_get0_data , const ASN1_STRING *, ___x, a0, , AMISSL_BASE_NAME) : LP1(0x722a, const unsigned char *, ASN1_STRING_get0_data , const ASN1_STRING *, ___x, a0, , AMISSL_BASE_NAME))
#undef ASN1_TIME_diff
#define ASN1_TIME_diff(___pday, ___psec, ___from, ___to) (_dash_tls_v4 ? LP4(0x3d9e, int, ASN1_TIME_diff , int *, ___pday, a0, int *, ___psec, a1, const ASN1_TIME *, ___from, a2, const ASN1_TIME *, ___to, a3, , AMISSL_BASE_NAME) : LP4(0x5bf8, int, ASN1_TIME_diff , int *, ___pday, a0, int *, ___psec, a1, const ASN1_TIME *, ___from, a2, const ASN1_TIME *, ___to, a3, , AMISSL_BASE_NAME))
#undef ASN1_TIME_to_tm
#define ASN1_TIME_to_tm(___s, ___tm) (_dash_tls_v4 ? LP2(0x51ae, int, ASN1_TIME_to_tm , const ASN1_TIME *, ___s, a0, struct tm *, ___tm, a1, , AMISSL_BASE_NAME) : LP2(0x777c, int, ASN1_TIME_to_tm , const ASN1_TIME *, ___s, a0, struct tm *, ___tm, a1, , AMISSL_BASE_NAME))
#undef EVP_DigestFinal_ex
#define EVP_DigestFinal_ex(___ctx, ___md, ___s) (_dash_tls_v4 ? LP3(0xb10, int, EVP_DigestFinal_ex , EVP_MD_CTX *, ___ctx, a0, unsigned char *, ___md, a1, unsigned int *, ___s, a2, , AMISSL_BASE_NAME) : LP3(0x105c, int, EVP_DigestFinal_ex , EVP_MD_CTX *, ___ctx, a0, unsigned char *, ___md, a1, unsigned int *, ___s, a2, , AMISSL_BASE_NAME))
#undef EVP_DigestInit_ex
#define EVP_DigestInit_ex(___ctx, ___type, ___impl) (_dash_tls_v4 ? LP3(0xb04, int, EVP_DigestInit_ex , EVP_MD_CTX *, ___ctx, a0, const EVP_MD *, ___type, a1, ENGINE *, ___impl, a2, , AMISSL_BASE_NAME) : LP3(0x1050, int, EVP_DigestInit_ex , EVP_MD_CTX *, ___ctx, a0, const EVP_MD *, ___type, a1, ENGINE *, ___impl, a2, , AMISSL_BASE_NAME))
#undef EVP_DigestUpdate
#define EVP_DigestUpdate(___ctx, ___d, ___cnt) (_dash_tls_v4 ? LP3(0xb0a, int, EVP_DigestUpdate , EVP_MD_CTX *, ___ctx, a0, const void *, ___d, a1, unsigned int, ___cnt, d0, , AMISSL_BASE_NAME) : LP3(0x1056, int, EVP_DigestUpdate , EVP_MD_CTX *, ___ctx, a0, const void *, ___d, a1, unsigned int, ___cnt, d0, , AMISSL_BASE_NAME))
#undef EVP_KEYMGMT_fetch
#define EVP_KEYMGMT_fetch(___ctx, ___algorithm, ___properties) (_dash_tls_v4 ? LP3(0x5bd4, EVP_KEYMGMT *, EVP_KEYMGMT_fetch , OSSL_LIB_CTX *, ___ctx, a0, const char *, ___algorithm, a1, const char *, ___properties, a2, , AMISSL_BASE_NAME) : LP3(0x462, EVP_KEYMGMT *, EVP_KEYMGMT_fetch , OSSL_LIB_CTX *, ___ctx, a0, const char *, ___algorithm, a1, const char *, ___properties, a2, , AMISSLEXT_BASE_NAME))
#undef EVP_KEYMGMT_free
#define EVP_KEYMGMT_free(___keymgmt) (_dash_tls_v4 ? LP1NR(0x5be0, EVP_KEYMGMT_free , EVP_KEYMGMT *, ___keymgmt, a0, , AMISSL_BASE_NAME) : LP1NR(0x46e, EVP_KEYMGMT_free , EVP_KEYMGMT *, ___keymgmt, a0, , AMISSLEXT_BASE_NAME))
#undef EVP_KEYMGMT_get0_provider
#define EVP_KEYMGMT_get0_provider(___keymgmt) (_dash_tls_v4 ? LP1(0x5be6, const OSSL_PROVIDER *, EVP_KEYMGMT_get0_provider , const EVP_KEYMGMT *, ___keymgmt, a0, , AMISSL_BASE_NAME) : LP1(0x474, const OSSL_PROVIDER *, EVP_KEYMGMT_get0_provider , const EVP_KEYMGMT *, ___keymgmt, a0, , AMISSLEXT_BASE_NAME))
#undef EVP_MD_CTX_free
#define EVP_MD_CTX_free(___ctx) (_dash_tls_v4 ? LP1NR(0x42b4, EVP_MD_CTX_free , EVP_MD_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1NR(0x638a, EVP_MD_CTX_free , EVP_MD_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef EVP_MD_CTX_new
#define EVP_MD_CTX_new() (_dash_tls_v4 ? LP0(0x42ba, EVP_MD_CTX *, EVP_MD_CTX_new , , AMISSL_BASE_NAME) : LP0(0x6396, EVP_MD_CTX *, EVP_MD_CTX_new , , AMISSL_BASE_NAME))
#undef EVP_MD_fetch
#define EVP_MD_fetch(___ctx, ___algorithm, ___properties) (_dash_tls_v4 ? LP3(0x5aba, EVP_MD *, EVP_MD_fetch , OSSL_LIB_CTX *, ___ctx, a0, const char *, ___algorithm, a1, const char *, ___properties, a2, , AMISSL_BASE_NAME) : LP3(0x342, EVP_MD *, EVP_MD_fetch , OSSL_LIB_CTX *, ___ctx, a0, const char *, ___algorithm, a1, const char *, ___properties, a2, , AMISSLEXT_BASE_NAME))
#undef EVP_MD_free
#define EVP_MD_free(___md) (_dash_tls_v4 ? LP1NR(0x5cd6, EVP_MD_free , EVP_MD *, ___md, a0, , AMISSL_BASE_NAME) : LP1NR(0x564, EVP_MD_free , EVP_MD *, ___md, a0, , AMISSLEXT_BASE_NAME))
#undef EVP_PKEY_CTX_free
#define EVP_PKEY_CTX_free(___ctx) (_dash_tls_v4 ? LP1NR(0x3a02, EVP_PKEY_CTX_free , EVP_PKEY_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1NR(0x5778, EVP_PKEY_CTX_free , EVP_PKEY_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef EVP_PKEY_CTX_new_from_name
#define EVP_PKEY_CTX_new_from_name(___libctx, ___name, ___propquery) (_dash_tls_v4 ? LP3(0x60d2, EVP_PKEY_CTX *, EVP_PKEY_CTX_new_from_name , OSSL_LIB_CTX *, ___libctx, a0, const char *, ___name, a1, const char *, ___propquery, a2, , AMISSL_BASE_NAME) : LP3(0x966, EVP_PKEY_CTX *, EVP_PKEY_CTX_new_from_name , OSSL_LIB_CTX *, ___libctx, a0, const char *, ___name, a1, const char *, ___propquery, a2, , AMISSLEXT_BASE_NAME))
#undef EVP_PKEY_free
#define EVP_PKEY_free(___pkey) (_dash_tls_v4 ? LP1NR(0xdda, EVP_PKEY_free , EVP_PKEY *, ___pkey, a0, , AMISSL_BASE_NAME) : LP1NR(0x13b0, EVP_PKEY_free , EVP_PKEY *, ___pkey, a0, , AMISSL_BASE_NAME))
#undef EVP_PKEY_generate
#define EVP_PKEY_generate(___ctx, ___ppkey) (_dash_tls_v4 ? LP2(0x6324, int, EVP_PKEY_generate , EVP_PKEY_CTX *, ___ctx, a0, EVP_PKEY **, ___ppkey, a1, , AMISSL_BASE_NAME) : LP2(0xbbe, int, EVP_PKEY_generate , EVP_PKEY_CTX *, ___ctx, a0, EVP_PKEY **, ___ppkey, a1, , AMISSLEXT_BASE_NAME))
#undef EVP_PKEY_get_raw_private_key
#define EVP_PKEY_get_raw_private_key(___pkey, ___priv, ___len) (_dash_tls_v4 ? LP3(0x5598, int, EVP_PKEY_get_raw_private_key , const EVP_PKEY *, ___pkey, a0, unsigned char *, ___priv, a1, size_t *, ___len, a2, , AMISSL_BASE_NAME) : LP3(0x7d52, int, EVP_PKEY_get_raw_private_key , const EVP_PKEY *, ___pkey, a0, unsigned char *, ___priv, a1, size_t *, ___len, a2, , AMISSL_BASE_NAME))
#undef EVP_PKEY_get_raw_public_key
#define EVP_PKEY_get_raw_public_key(___pkey, ___pub, ___len) (_dash_tls_v4 ? LP3(0x5592, int, EVP_PKEY_get_raw_public_key , const EVP_PKEY *, ___pkey, a0, unsigned char *, ___pub, a1, size_t *, ___len, a2, , AMISSL_BASE_NAME) : LP3(0x7d4c, int, EVP_PKEY_get_raw_public_key , const EVP_PKEY *, ___pkey, a0, unsigned char *, ___pub, a1, size_t *, ___len, a2, , AMISSL_BASE_NAME))
#undef EVP_PKEY_keygen_init
#define EVP_PKEY_keygen_init(___ctx) (_dash_tls_v4 ? LP1(0x357c, int, EVP_PKEY_keygen_init , EVP_PKEY_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x5232, int, EVP_PKEY_keygen_init , EVP_PKEY_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef EVP_set_default_properties
#define EVP_set_default_properties(___libctx, ___propq) (_dash_tls_v4 ? LP2(0x5ac0, int, EVP_set_default_properties , OSSL_LIB_CTX *, ___libctx, a0, const char *, ___propq, a1, , AMISSL_BASE_NAME) : LP2(0x348, int, EVP_set_default_properties , OSSL_LIB_CTX *, ___libctx, a0, const char *, ___propq, a1, , AMISSLEXT_BASE_NAME))
#undef EVP_sha256
#define EVP_sha256() (_dash_tls_v4 ? LP0(0x2ab4, const EVP_MD *, EVP_sha256 , , AMISSL_BASE_NAME) : LP0(0x3b58, const EVP_MD *, EVP_sha256 , , AMISSL_BASE_NAME))
#undef OPENSSL_init_ssl
#define OPENSSL_init_ssl(___opts, ___settings) (_dash_tls_v4 ? LP2(0x4578, int, OPENSSL_init_ssl , uint64_t, ___opts, d0, const OPENSSL_INIT_SETTINGS *, ___settings, a0, , AMISSL_BASE_NAME) : LP2(0x67c8, int, OPENSSL_init_ssl , uint64_t, ___opts, d0, const OPENSSL_INIT_SETTINGS *, ___settings, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_deep_copy
#define OPENSSL_sk_deep_copy(___sk, ___c, ___f) (_dash_tls_v4 ? LP3(0x3e76, OPENSSL_STACK *, OPENSSL_sk_deep_copy , const OPENSSL_STACK *, ___sk, a0, OPENSSL_sk_copyfunc, ___c, a1, OPENSSL_sk_freefunc, ___f, a2, , AMISSL_BASE_NAME) : LP3(0x5d5a, OPENSSL_STACK *, OPENSSL_sk_deep_copy , const OPENSSL_STACK *, ___sk, a0, OPENSSL_sk_copyfunc, ___c, a1, OPENSSL_sk_freefunc, ___f, a2, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_delete
#define OPENSSL_sk_delete(___st, ___loc) (_dash_tls_v4 ? LP2(0x1b54, void *, OPENSSL_sk_delete , OPENSSL_STACK *, ___st, a0, int, ___loc, d0, , AMISSL_BASE_NAME) : LP2(0x249c, void *, OPENSSL_sk_delete , OPENSSL_STACK *, ___st, a0, int, ___loc, d0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_delete_ptr
#define OPENSSL_sk_delete_ptr(___st, ___p) (_dash_tls_v4 ? LP2(0x1b5a, void *, OPENSSL_sk_delete_ptr , OPENSSL_STACK *, ___st, a0, const void *, ___p, a1, , AMISSL_BASE_NAME) : LP2(0x24a2, void *, OPENSSL_sk_delete_ptr , OPENSSL_STACK *, ___st, a0, const void *, ___p, a1, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_dup
#define OPENSSL_sk_dup(___st) (_dash_tls_v4 ? LP1(0x1b8a, OPENSSL_STACK *, OPENSSL_sk_dup , const OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME) : LP1(0x24d2, OPENSSL_STACK *, OPENSSL_sk_dup , const OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_find
#define OPENSSL_sk_find(___st, ___data) (_dash_tls_v4 ? LP2(0x1b60, int, OPENSSL_sk_find , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME) : LP2(0x24a8, int, OPENSSL_sk_find , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_find_all
#define OPENSSL_sk_find_all(___st, ___data, ___pnum) (_dash_tls_v4 ? LP3(0x6be8, int, OPENSSL_sk_find_all , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, int *, ___pnum, a2, , AMISSL_BASE_NAME) : LP3(0x14ca, int, OPENSSL_sk_find_all , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, int *, ___pnum, a2, , AMISSLEXT_BASE_NAME))
#undef OPENSSL_sk_find_ex
#define OPENSSL_sk_find_ex(___st, ___data) (_dash_tls_v4 ? LP2(0x324c, int, OPENSSL_sk_find_ex , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME) : LP2(0x4e18, int, OPENSSL_sk_find_ex , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_free
#define OPENSSL_sk_free(___a) (_dash_tls_v4 ? LP1NR(0x1b42, OPENSSL_sk_free , OPENSSL_STACK *, ___a, a0, , AMISSL_BASE_NAME) : LP1NR(0x248a, OPENSSL_sk_free , OPENSSL_STACK *, ___a, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_insert
#define OPENSSL_sk_insert(___sk, ___data, ___where) (_dash_tls_v4 ? LP3(0x1b4e, int, OPENSSL_sk_insert , OPENSSL_STACK *, ___sk, a0, const void *, ___data, a1, int, ___where, d0, , AMISSL_BASE_NAME) : LP3(0x2496, int, OPENSSL_sk_insert , OPENSSL_STACK *, ___sk, a0, const void *, ___data, a1, int, ___where, d0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_is_sorted
#define OPENSSL_sk_is_sorted(___st) (_dash_tls_v4 ? LP1(0x1b96, int, OPENSSL_sk_is_sorted , const OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME) : LP1(0x24de, int, OPENSSL_sk_is_sorted , const OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_new
#define OPENSSL_sk_new(___cmp) (_dash_tls_v4 ? LP1FP(0x1b36, OPENSSL_STACK *, OPENSSL_sk_new , __fpt, ___cmp, a0, , AMISSL_BASE_NAME, int (*__fpt)(const void *,const void *)) : LP1FP(0x247e, OPENSSL_STACK *, OPENSSL_sk_new , __fpt, ___cmp, a0, , AMISSL_BASE_NAME, int (*__fpt)(const void *,const void *)))
#undef OPENSSL_sk_new_null
#define OPENSSL_sk_new_null() (_dash_tls_v4 ? LP0(0x1b3c, OPENSSL_STACK *, OPENSSL_sk_new_null , , AMISSL_BASE_NAME) : LP0(0x2484, OPENSSL_STACK *, OPENSSL_sk_new_null , , AMISSL_BASE_NAME))
#undef OPENSSL_sk_new_reserve
#define OPENSSL_sk_new_reserve(___c, ___n) (_dash_tls_v4 ? LP2(0x531c, OPENSSL_STACK *, OPENSSL_sk_new_reserve , OPENSSL_sk_compfunc, ___c, a0, int, ___n, d0, , AMISSL_BASE_NAME) : LP2(0x79b6, OPENSSL_STACK *, OPENSSL_sk_new_reserve , OPENSSL_sk_compfunc, ___c, a0, int, ___n, d0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_num
#define OPENSSL_sk_num(___a) (_dash_tls_v4 ? LP1(0x1b24, int, OPENSSL_sk_num , const OPENSSL_STACK *, ___a, a0, , AMISSL_BASE_NAME) : LP1(0x246c, int, OPENSSL_sk_num , const OPENSSL_STACK *, ___a, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_pop
#define OPENSSL_sk_pop(___st) (_dash_tls_v4 ? LP1(0x1b78, void *, OPENSSL_sk_pop , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME) : LP1(0x24c0, void *, OPENSSL_sk_pop , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_pop_free
#define OPENSSL_sk_pop_free(___st, ___func) (_dash_tls_v4 ? LP2NRFP(0x1b48, OPENSSL_sk_pop_free , OPENSSL_STACK *, ___st, a0, __fpt, ___func, a1, , AMISSL_BASE_NAME, void (*__fpt)(void *)) : LP2NRFP(0x2490, OPENSSL_sk_pop_free , OPENSSL_STACK *, ___st, a0, __fpt, ___func, a1, , AMISSL_BASE_NAME, void (*__fpt)(void *)))
#undef OPENSSL_sk_push
#define OPENSSL_sk_push(___st, ___data) (_dash_tls_v4 ? LP2(0x1b66, int, OPENSSL_sk_push , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME) : LP2(0x24ae, int, OPENSSL_sk_push , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_reserve
#define OPENSSL_sk_reserve(___st, ___n) (_dash_tls_v4 ? LP2(0x5316, int, OPENSSL_sk_reserve , OPENSSL_STACK *, ___st, a0, int, ___n, d0, , AMISSL_BASE_NAME) : LP2(0x79a4, int, OPENSSL_sk_reserve , OPENSSL_STACK *, ___st, a0, int, ___n, d0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_set
#define OPENSSL_sk_set(___a, ___b, ___c) (_dash_tls_v4 ? LP3(0x1b30, void *, OPENSSL_sk_set , OPENSSL_STACK *, ___a, a0, int, ___b, d0, const void *, ___c, a1, , AMISSL_BASE_NAME) : LP3(0x2478, void *, OPENSSL_sk_set , OPENSSL_STACK *, ___a, a0, int, ___b, d0, const void *, ___c, a1, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_set_cmp_func
#define OPENSSL_sk_set_cmp_func(___sk, ___c) (_dash_tls_v4 ? LP2FPFR(0x1b84, __fpr, OPENSSL_sk_set_cmp_func , OPENSSL_STACK *, ___sk, a0, __fpt, ___c, a1, , AMISSL_BASE_NAME, int (*__fpt)(const void *,const void *), int (*__fpr)(const void *, const void *)) : LP2FPFR(0x24cc, __fpr, OPENSSL_sk_set_cmp_func , OPENSSL_STACK *, ___sk, a0, __fpt, ___c, a1, , AMISSL_BASE_NAME, int (*__fpt)(const void *,const void *), int (*__fpr)(const void *, const void *)))
#undef OPENSSL_sk_set_thunks
#define OPENSSL_sk_set_thunks(___st, ___f_thunk) (_dash_tls_v4 ? LP2(0x7ae8, OPENSSL_STACK *, OPENSSL_sk_set_thunks , OPENSSL_STACK *, ___st, a0, OPENSSL_sk_freefunc_thunk, ___f_thunk, d0, , AMISSL_BASE_NAME) : LP2(0x2406, OPENSSL_STACK *, OPENSSL_sk_set_thunks , OPENSSL_STACK *, ___st, a0, OPENSSL_sk_freefunc_thunk, ___f_thunk, d0, , AMISSLEXT_BASE_NAME))
#undef OPENSSL_sk_shift
#define OPENSSL_sk_shift(___st) (_dash_tls_v4 ? LP1(0x1b72, void *, OPENSSL_sk_shift , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME) : LP1(0x24ba, void *, OPENSSL_sk_shift , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_sort
#define OPENSSL_sk_sort(___st) (_dash_tls_v4 ? LP1NR(0x1b90, OPENSSL_sk_sort , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME) : LP1NR(0x24d8, OPENSSL_sk_sort , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_unshift
#define OPENSSL_sk_unshift(___st, ___data) (_dash_tls_v4 ? LP2(0x1b6c, int, OPENSSL_sk_unshift , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME) : LP2(0x24b4, int, OPENSSL_sk_unshift , OPENSSL_STACK *, ___st, a0, const void *, ___data, a1, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_value
#define OPENSSL_sk_value(___a, ___b) (_dash_tls_v4 ? LP2(0x1b2a, void *, OPENSSL_sk_value , const OPENSSL_STACK *, ___a, a0, int, ___b, d0, , AMISSL_BASE_NAME) : LP2(0x2472, void *, OPENSSL_sk_value , const OPENSSL_STACK *, ___a, a0, int, ___b, d0, , AMISSL_BASE_NAME))
#undef OPENSSL_sk_zero
#define OPENSSL_sk_zero(___st) (_dash_tls_v4 ? LP1NR(0x1b7e, OPENSSL_sk_zero , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME) : LP1NR(0x24c6, OPENSSL_sk_zero , OPENSSL_STACK *, ___st, a0, , AMISSL_BASE_NAME))
#undef OSSL_PROVIDER_add_builtin
#define OSSL_PROVIDER_add_builtin(___a, ___name, ___init_fn) (_dash_tls_v4 ? LP3(0x57ba, int, OSSL_PROVIDER_add_builtin , OSSL_LIB_CTX *, ___a, a0, const char *, ___name, a1, OSSL_provider_init_fn *, ___init_fn, a2, , AMISSL_BASE_NAME) : LP3(0x42, int, OSSL_PROVIDER_add_builtin , OSSL_LIB_CTX *, ___a, a0, const char *, ___name, a1, OSSL_provider_init_fn *, ___init_fn, a2, , AMISSLEXT_BASE_NAME))
#undef OSSL_PROVIDER_load
#define OSSL_PROVIDER_load(___a, ___name) (_dash_tls_v4 ? LP2(0x57a8, OSSL_PROVIDER *, OSSL_PROVIDER_load , OSSL_LIB_CTX *, ___a, a0, const char *, ___name, a1, , AMISSL_BASE_NAME) : LP2(0x30, OSSL_PROVIDER *, OSSL_PROVIDER_load , OSSL_LIB_CTX *, ___a, a0, const char *, ___name, a1, , AMISSLEXT_BASE_NAME))
#undef OSSL_PROVIDER_unload
#define OSSL_PROVIDER_unload(___prov) (_dash_tls_v4 ? LP1(0x57b4, int, OSSL_PROVIDER_unload , OSSL_PROVIDER *, ___prov, a0, , AMISSL_BASE_NAME) : LP1(0x3c, int, OSSL_PROVIDER_unload , OSSL_PROVIDER *, ___prov, a0, , AMISSLEXT_BASE_NAME))
#undef RAND_priv_bytes
#define RAND_priv_bytes(___buf, ___num) (_dash_tls_v4 ? LP2(0x52a4, int, RAND_priv_bytes , unsigned char *, ___buf, a0, int, ___num, d0, , AMISSL_BASE_NAME) : LP2(0x791a, int, RAND_priv_bytes , unsigned char *, ___buf, a0, int, ___num, d0, , AMISSL_BASE_NAME))
#undef RAND_seed
#define RAND_seed(___buf, ___num) (_dash_tls_v4 ? LP2NR(0x1746, RAND_seed , const void *, ___buf, a0, int, ___num, d0, , AMISSL_BASE_NAME) : LP2NR(0x1f86, RAND_seed , const void *, ___buf, a0, int, ___num, d0, , AMISSL_BASE_NAME))
#undef SSL_CTX_ctrl
#define SSL_CTX_ctrl(___ctx, ___cmd, ___larg, ___parg) (_dash_tls_v4 ? LP4(0x19e6, long, SSL_CTX_ctrl , SSL_CTX *, ___ctx, a0, int, ___cmd, d0, long, ___larg, d1, void *, ___parg, a1, , AMISSL_BASE_NAME) : LP4(0x22a4, long, SSL_CTX_ctrl , SSL_CTX *, ___ctx, a0, int, ___cmd, d0, long, ___larg, d1, void *, ___parg, a1, , AMISSL_BASE_NAME))
#undef SSL_CTX_free
#define SSL_CTX_free(___a) (_dash_tls_v4 ? LP1NR(0x17be, SSL_CTX_free , SSL_CTX *, ___a, a0, , AMISSL_BASE_NAME) : LP1NR(0x2016, SSL_CTX_free , SSL_CTX *, ___a, a0, , AMISSL_BASE_NAME))
#undef SSL_CTX_get_cert_store
#define SSL_CTX_get_cert_store(___a) (_dash_tls_v4 ? LP1(0x17d0, X509_STORE *, SSL_CTX_get_cert_store , const SSL_CTX *, ___a, a0, , AMISSL_BASE_NAME) : LP1(0x2028, X509_STORE *, SSL_CTX_get_cert_store , const SSL_CTX *, ___a, a0, , AMISSL_BASE_NAME))
#undef SSL_CTX_new
#define SSL_CTX_new(___meth) (_dash_tls_v4 ? LP1(0x17b8, SSL_CTX *, SSL_CTX_new , const SSL_METHOD *, ___meth, a0, , AMISSL_BASE_NAME) : LP1(0x2010, SSL_CTX *, SSL_CTX_new , const SSL_METHOD *, ___meth, a0, , AMISSL_BASE_NAME))
#undef SSL_CTX_set_cert_verify_callback
#define SSL_CTX_set_cert_verify_callback(___ctx, ___cb, ___arg) (_dash_tls_v4 ? LP3NRFP(0x1956, SSL_CTX_set_cert_verify_callback , SSL_CTX *, ___ctx, a0, __fpt, ___cb, a1, void *, ___arg, a2, , AMISSL_BASE_NAME, int (*__fpt)(X509_STORE_CTX *,void *)) : LP3NRFP(0x2208, SSL_CTX_set_cert_verify_callback , SSL_CTX *, ___ctx, a0, __fpt, ___cb, a1, void *, ___arg, a2, , AMISSL_BASE_NAME, int (*__fpt)(X509_STORE_CTX *,void *)))
#undef SSL_CTX_set_ciphersuites
#define SSL_CTX_set_ciphersuites(___ctx, ___str) (_dash_tls_v4 ? LP2(0x4f74, int, SSL_CTX_set_ciphersuites , SSL_CTX *, ___ctx, a0, const char *, ___str, a1, , AMISSL_BASE_NAME) : LP2(0x74fa, int, SSL_CTX_set_ciphersuites , SSL_CTX *, ___ctx, a0, const char *, ___str, a1, , AMISSL_BASE_NAME))
#undef SSL_CTX_set_default_verify_paths
#define SSL_CTX_set_default_verify_paths(___ctx) (_dash_tls_v4 ? LP1(0x1abe, int, SSL_CTX_set_default_verify_paths , SSL_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x23d0, int, SSL_CTX_set_default_verify_paths , SSL_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef SSL_CTX_set_verify
#define SSL_CTX_set_verify(___ctx, ___mode, ___callback) (_dash_tls_v4 ? LP3NRFP(0x194a, SSL_CTX_set_verify , SSL_CTX *, ___ctx, a0, int, ___mode, d0, __fpt, ___callback, a1, , AMISSL_BASE_NAME, int (*__fpt)(int,X509_STORE_CTX *)) : LP3NRFP(0x21fc, SSL_CTX_set_verify , SSL_CTX *, ___ctx, a0, int, ___mode, d0, __fpt, ___callback, a1, , AMISSL_BASE_NAME, int (*__fpt)(int,X509_STORE_CTX *)))
#undef SSL_SESSION_free
#define SSL_SESSION_free(___ses) (_dash_tls_v4 ? LP1NR(0x18f6, SSL_SESSION_free , SSL_SESSION *, ___ses, a0, , AMISSL_BASE_NAME) : LP1NR(0x21a8, SSL_SESSION_free , SSL_SESSION *, ___ses, a0, , AMISSL_BASE_NAME))
#undef SSL_SESSION_is_resumable
#define SSL_SESSION_is_resumable(___s) (_dash_tls_v4 ? LP1(0x4e6c, int, SSL_SESSION_is_resumable , const SSL_SESSION *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x73f2, int, SSL_SESSION_is_resumable , const SSL_SESSION *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_connect
#define SSL_connect(___ssl) (_dash_tls_v4 ? LP1(0x19c2, int, SSL_connect , SSL *, ___ssl, a0, , AMISSL_BASE_NAME) : LP1(0x2280, int, SSL_connect , SSL *, ___ssl, a0, , AMISSL_BASE_NAME))
#undef SSL_ctrl
#define SSL_ctrl(___ssl, ___cmd, ___larg, ___parg) (_dash_tls_v4 ? LP4(0x19da, long, SSL_ctrl , SSL *, ___ssl, a0, int, ___cmd, d0, long, ___larg, d1, void *, ___parg, a1, , AMISSL_BASE_NAME) : LP4(0x2298, long, SSL_ctrl , SSL *, ___ssl, a0, int, ___cmd, d0, long, ___larg, d1, void *, ___parg, a1, , AMISSL_BASE_NAME))
#undef SSL_free
#define SSL_free(___ssl) (_dash_tls_v4 ? LP1NR(0x19b6, SSL_free , SSL *, ___ssl, a0, , AMISSL_BASE_NAME) : LP1NR(0x2274, SSL_free , SSL *, ___ssl, a0, , AMISSL_BASE_NAME))
#undef SSL_get0_param
#define SSL_get0_param(___ssl) (_dash_tls_v4 ? LP1(0x3f9c, X509_VERIFY_PARAM *, SSL_get0_param , SSL *, ___ssl, a0, , AMISSL_BASE_NAME) : LP1(0x5ec8, X509_VERIFY_PARAM *, SSL_get0_param , SSL *, ___ssl, a0, , AMISSL_BASE_NAME))
#undef SSL_get0_peer_certificate
#define SSL_get0_peer_certificate(___s) (_dash_tls_v4 ? LP1(0x565e, X509 *, SSL_get0_peer_certificate , const SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x7e7e, X509 *, SSL_get0_peer_certificate , const SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_get1_session
#define SSL_get1_session(___ssl) (_dash_tls_v4 ? LP1(0x1ad0, SSL_SESSION *, SSL_get1_session , SSL *, ___ssl, a0, , AMISSL_BASE_NAME) : LP1(0x23e2, SSL_SESSION *, SSL_get1_session , SSL *, ___ssl, a0, , AMISSL_BASE_NAME))
#undef SSL_get_error
#define SSL_get_error(___s, ___ret_code) (_dash_tls_v4 ? LP2(0x19f2, int, SSL_get_error , const SSL *, ___s, a0, int, ___ret_code, d0, , AMISSL_BASE_NAME) : LP2(0x22b0, int, SSL_get_error , const SSL *, ___s, a0, int, ___ret_code, d0, , AMISSL_BASE_NAME))
#undef SSL_get_fd
#define SSL_get_fd(___s) (_dash_tls_v4 ? LP1(0x1800, int, SSL_get_fd , const SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x207c, int, SSL_get_fd , const SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_get_peer_cert_chain
#define SSL_get_peer_cert_chain(___s) (_dash_tls_v4 ? LP1(0x1932, STACK_OF(X509) *, SSL_get_peer_cert_chain , const SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x21e4, STACK_OF(X509) *, SSL_get_peer_cert_chain , const SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_get_state
#define SSL_get_state(___ssl) (_dash_tls_v4 ? LP1(0x464a, OSSL_HANDSHAKE_STATE, SSL_get_state , const SSL *, ___ssl, a0, , AMISSL_BASE_NAME) : LP1(0x68a6, OSSL_HANDSHAKE_STATE, SSL_get_state , const SSL *, ___ssl, a0, , AMISSL_BASE_NAME))
#undef SSL_get_verify_result
#define SSL_get_verify_result(___ssl) (_dash_tls_v4 ? LP1(0x1aee, long, SSL_get_verify_result , const SSL *, ___ssl, a0, , AMISSL_BASE_NAME) : LP1(0x2406, long, SSL_get_verify_result , const SSL *, ___ssl, a0, , AMISSL_BASE_NAME))
#undef SSL_new
#define SSL_new(___ctx) (_dash_tls_v4 ? LP1(0x1992, SSL *, SSL_new , SSL_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x2250, SSL *, SSL_new , SSL_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef SSL_pending
#define SSL_pending(___s) (_dash_tls_v4 ? LP1(0x1824, int, SSL_pending , const SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x20a0, int, SSL_pending , const SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_read
#define SSL_read(___ssl, ___buf, ___num) (_dash_tls_v4 ? LP3(0x19c8, int, SSL_read , SSL *, ___ssl, a0, void *, ___buf, a1, int, ___num, d0, , AMISSL_BASE_NAME) : LP3(0x2286, int, SSL_read , SSL *, ___ssl, a0, void *, ___buf, a1, int, ___num, d0, , AMISSL_BASE_NAME))
#undef SSL_session_reused
#define SSL_session_reused(___s) (_dash_tls_v4 ? LP1(0x4680, int, SSL_session_reused , const SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x68dc, int, SSL_session_reused , const SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_set_ciphersuites
#define SSL_set_ciphersuites(___s, ___str) (_dash_tls_v4 ? LP2(0x4f7a, int, SSL_set_ciphersuites , SSL *, ___s, a0, const char *, ___str, a1, , AMISSL_BASE_NAME) : LP2(0x7500, int, SSL_set_ciphersuites , SSL *, ___s, a0, const char *, ___str, a1, , AMISSL_BASE_NAME))
#undef SSL_set_connect_state
#define SSL_set_connect_state(___s) (_dash_tls_v4 ? LP1NR(0x1a64, SSL_set_connect_state , SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1NR(0x2370, SSL_set_connect_state , SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_set_fd
#define SSL_set_fd(___s, ___fd) (_dash_tls_v4 ? LP2(0x182a, int, SSL_set_fd , SSL *, ___s, a0, int, ___fd, d0, , AMISSL_BASE_NAME) : LP2(0x20a6, int, SSL_set_fd , SSL *, ___s, a0, int, ___fd, d0, , AMISSL_BASE_NAME))
#undef SSL_set_session
#define SSL_set_session(___to, ___session) (_dash_tls_v4 ? LP2(0x1902, int, SSL_set_session , SSL *, ___to, a0, SSL_SESSION *, ___session, a1, , AMISSL_BASE_NAME) : LP2(0x21b4, int, SSL_set_session , SSL *, ___to, a0, SSL_SESSION *, ___session, a1, , AMISSL_BASE_NAME))
#undef SSL_set_verify_result
#define SSL_set_verify_result(___ssl, ___v) (_dash_tls_v4 ? LP2NR(0x1ae8, SSL_set_verify_result , SSL *, ___ssl, a0, long, ___v, d0, , AMISSL_BASE_NAME) : LP2NR(0x2400, SSL_set_verify_result , SSL *, ___ssl, a0, long, ___v, d0, , AMISSL_BASE_NAME))
#undef SSL_shutdown
#define SSL_shutdown(___s) (_dash_tls_v4 ? LP1(0x1a16, int, SSL_shutdown , SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x2322, int, SSL_shutdown , SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_want
#define SSL_want(___s) (_dash_tls_v4 ? LP1(0x17dc, int, SSL_want , const SSL *, ___s, a0, , AMISSL_BASE_NAME) : LP1(0x2034, int, SSL_want , const SSL *, ___s, a0, , AMISSL_BASE_NAME))
#undef SSL_write
#define SSL_write(___ssl, ___buf, ___num) (_dash_tls_v4 ? LP3(0x19d4, int, SSL_write , SSL *, ___ssl, a0, const void *, ___buf, a1, int, ___num, d0, , AMISSL_BASE_NAME) : LP3(0x2292, int, SSL_write , SSL *, ___ssl, a0, const void *, ___buf, a1, int, ___num, d0, , AMISSL_BASE_NAME))
#undef TLS_client_method
#define TLS_client_method() (_dash_tls_v4 ? LP0(0x46d4, const SSL_METHOD *, TLS_client_method , , AMISSL_BASE_NAME) : LP0(0x6936, const SSL_METHOD *, TLS_client_method , , AMISSL_BASE_NAME))
#undef X509_NAME_ENTRY_get_data
#define X509_NAME_ENTRY_get_data(___ne) (_dash_tls_v4 ? LP1(0x22aa, ASN1_STRING *, X509_NAME_ENTRY_get_data , const X509_NAME_ENTRY *, ___ne, a0, , AMISSL_BASE_NAME) : LP1(0x2cd6, ASN1_STRING *, X509_NAME_ENTRY_get_data , const X509_NAME_ENTRY *, ___ne, a0, , AMISSL_BASE_NAME))
#undef X509_NAME_get_entry
#define X509_NAME_get_entry(___name, ___loc) (_dash_tls_v4 ? LP2(0x2262, X509_NAME_ENTRY *, X509_NAME_get_entry , const X509_NAME *, ___name, a0, int, ___loc, d0, , AMISSL_BASE_NAME) : LP2(0x2c8e, X509_NAME_ENTRY *, X509_NAME_get_entry , const X509_NAME *, ___name, a0, int, ___loc, d0, , AMISSL_BASE_NAME))
#undef X509_NAME_get_index_by_NID
#define X509_NAME_get_index_by_NID(___name, ___nid, ___lastpos) (_dash_tls_v4 ? LP3(0x2256, int, X509_NAME_get_index_by_NID , const X509_NAME *, ___name, a0, int, ___nid, d0, int, ___lastpos, d1, , AMISSL_BASE_NAME) : LP3(0x2c82, int, X509_NAME_get_index_by_NID , const X509_NAME *, ___name, a0, int, ___nid, d0, int, ___lastpos, d1, , AMISSL_BASE_NAME))
#undef X509_NAME_oneline
#define X509_NAME_oneline(___a, ___buf, ___size) (_dash_tls_v4 ? LP3(0x20f4, char *, X509_NAME_oneline , const X509_NAME *, ___a, a0, char *, ___buf, a1, int, ___size, d0, , AMISSL_BASE_NAME) : LP3(0x2ae4, char *, X509_NAME_oneline , const X509_NAME *, ___a, a0, char *, ___buf, a1, int, ___size, d0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_cleanup
#define X509_STORE_CTX_cleanup(___ctx) (_dash_tls_v4 ? LP1NR(0x253e, X509_STORE_CTX_cleanup , X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1NR(0x2f82, X509_STORE_CTX_cleanup , X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_free
#define X509_STORE_CTX_free(___ctx) (_dash_tls_v4 ? LP1NR(0x252c, X509_STORE_CTX_free , X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1NR(0x2f70, X509_STORE_CTX_free , X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_get0_cert
#define X509_STORE_CTX_get0_cert(___ctx) (_dash_tls_v4 ? LP1(0x4a58, X509 *, X509_STORE_CTX_get0_cert , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x6f90, X509 *, X509_STORE_CTX_get0_cert , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_get0_chain
#define X509_STORE_CTX_get0_chain(___ctx) (_dash_tls_v4 ? LP1(0x25e0, STACK_OF(X509) *, X509_STORE_CTX_get0_chain , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x302a, STACK_OF(X509) *, X509_STORE_CTX_get0_chain , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_get0_param
#define X509_STORE_CTX_get0_param(___ctx) (_dash_tls_v4 ? LP1(0x3234, X509_VERIFY_PARAM *, X509_STORE_CTX_get0_param , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x4dee, X509_VERIFY_PARAM *, X509_STORE_CTX_get0_param , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_get_error
#define X509_STORE_CTX_get_error(___ctx) (_dash_tls_v4 ? LP1(0x25c8, int, X509_STORE_CTX_get_error , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x3012, int, X509_STORE_CTX_get_error , const X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_init
#define X509_STORE_CTX_init(___ctx, ___trust_store, ___target, ___untrusted) (_dash_tls_v4 ? LP4(0x2532, int, X509_STORE_CTX_init , X509_STORE_CTX *, ___ctx, a0, X509_STORE *, ___trust_store, a1, X509 *, ___target, a2, STACK_OF(X509) *, ___untrusted, a3, , AMISSL_BASE_NAME) : LP4(0x2f76, int, X509_STORE_CTX_init , X509_STORE_CTX *, ___ctx, a0, X509_STORE *, ___trust_store, a1, X509 *, ___target, a2, STACK_OF(X509) *, ___untrusted, a3, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_new
#define X509_STORE_CTX_new() (_dash_tls_v4 ? LP0(0x2520, X509_STORE_CTX *, X509_STORE_CTX_new , , AMISSL_BASE_NAME) : LP0(0x2f64, X509_STORE_CTX *, X509_STORE_CTX_new , , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_set0_trusted_stack
#define X509_STORE_CTX_set0_trusted_stack(___ctx, ___sk) (_dash_tls_v4 ? LP2NR(0x2538, X509_STORE_CTX_set0_trusted_stack , X509_STORE_CTX *, ___ctx, a0, STACK_OF(X509) *, ___sk, a1, , AMISSL_BASE_NAME) : LP2NR(0x2f7c, X509_STORE_CTX_set0_trusted_stack , X509_STORE_CTX *, ___ctx, a0, STACK_OF(X509) *, ___sk, a1, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_set_default
#define X509_STORE_CTX_set_default(___ctx, ___name) (_dash_tls_v4 ? LP2(0x3294, int, X509_STORE_CTX_set_default , X509_STORE_CTX *, ___ctx, a0, const char *, ___name, a1, , AMISSL_BASE_NAME) : LP2(0x4e66, int, X509_STORE_CTX_set_default , X509_STORE_CTX *, ___ctx, a0, const char *, ___name, a1, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_set_flags
#define X509_STORE_CTX_set_flags(___ctx, ___flags) (_dash_tls_v4 ? LP2NR(0x2604, X509_STORE_CTX_set_flags , X509_STORE_CTX *, ___ctx, a0, unsigned long, ___flags, d0, , AMISSL_BASE_NAME) : LP2NR(0x304e, X509_STORE_CTX_set_flags , X509_STORE_CTX *, ___ctx, a0, unsigned long, ___flags, d0, , AMISSL_BASE_NAME))
#undef X509_STORE_CTX_set_verify_cb
#define X509_STORE_CTX_set_verify_cb(___ctx, ___verify_cb) (_dash_tls_v4 ? LP2NRFP(0x2610, X509_STORE_CTX_set_verify_cb , X509_STORE_CTX *, ___ctx, a0, __fpt, ___verify_cb, a1, , AMISSL_BASE_NAME, int (*__fpt)(int,X509_STORE_CTX *)) : LP2NRFP(0x305a, X509_STORE_CTX_set_verify_cb , X509_STORE_CTX *, ___ctx, a0, __fpt, ___verify_cb, a1, , AMISSL_BASE_NAME, int (*__fpt)(int,X509_STORE_CTX *)))
#undef X509_VERIFY_PARAM_set1
#define X509_VERIFY_PARAM_set1(___to, ___from) (_dash_tls_v4 ? LP2(0x329a, int, X509_VERIFY_PARAM_set1 , X509_VERIFY_PARAM *, ___to, a0, const X509_VERIFY_PARAM *, ___from, a1, , AMISSL_BASE_NAME) : LP2(0x4e6c, int, X509_VERIFY_PARAM_set1 , X509_VERIFY_PARAM *, ___to, a0, const X509_VERIFY_PARAM *, ___from, a1, , AMISSL_BASE_NAME))
#undef X509_VERIFY_PARAM_set1_host
#define X509_VERIFY_PARAM_set1_host(___param, ___name, ___namelen) (_dash_tls_v4 ? LP3(0x3ed6, int, X509_VERIFY_PARAM_set1_host , X509_VERIFY_PARAM *, ___param, a0, const char *, ___name, a1, size_t, ___namelen, d0, , AMISSL_BASE_NAME) : LP3(0x5dc6, int, X509_VERIFY_PARAM_set1_host , X509_VERIFY_PARAM *, ___param, a0, const char *, ___name, a1, size_t, ___namelen, d0, , AMISSL_BASE_NAME))
#undef X509_VERIFY_PARAM_set1_ip
#define X509_VERIFY_PARAM_set1_ip(___param, ___ip, ___iplen) (_dash_tls_v4 ? LP3(0x3edc, int, X509_VERIFY_PARAM_set1_ip , X509_VERIFY_PARAM *, ___param, a0, const unsigned char *, ___ip, a1, size_t, ___iplen, d0, , AMISSL_BASE_NAME) : LP3(0x5dcc, int, X509_VERIFY_PARAM_set1_ip , X509_VERIFY_PARAM *, ___param, a0, const unsigned char *, ___ip, a1, size_t, ___iplen, d0, , AMISSL_BASE_NAME))
#undef X509_digest
#define X509_digest(___data, ___type, ___md, ___len) (_dash_tls_v4 ? LP4(0x1d46, int, X509_digest , const X509 *, ___data, a0, const EVP_MD *, ___type, a1, unsigned char *, ___md, a2, unsigned int *, ___len, a3, , AMISSL_BASE_NAME) : LP4(0x26c4, int, X509_digest , const X509 *, ___data, a0, const EVP_MD *, ___type, a1, unsigned char *, ___md, a2, unsigned int *, ___len, a3, , AMISSL_BASE_NAME))
#undef X509_get0_notAfter
#define X509_get0_notAfter(___x) (_dash_tls_v4 ? LP1(0x4cc8, const ASN1_TIME *, X509_get0_notAfter , const X509 *, ___x, a0, , AMISSL_BASE_NAME) : LP1(0x7236, const ASN1_TIME *, X509_get0_notAfter , const X509 *, ___x, a0, , AMISSL_BASE_NAME))
#undef X509_get0_notBefore
#define X509_get0_notBefore(___x) (_dash_tls_v4 ? LP1(0x4cc2, const ASN1_TIME *, X509_get0_notBefore , const X509 *, ___x, a0, , AMISSL_BASE_NAME) : LP1(0x7230, const ASN1_TIME *, X509_get0_notBefore , const X509 *, ___x, a0, , AMISSL_BASE_NAME))
#undef X509_get_issuer_name
#define X509_get_issuer_name(___a) (_dash_tls_v4 ? LP1(0x2124, X509_NAME *, X509_get_issuer_name , const X509 *, ___a, a0, , AMISSL_BASE_NAME) : LP1(0x2b26, X509_NAME *, X509_get_issuer_name , const X509 *, ___a, a0, , AMISSL_BASE_NAME))
#undef X509_get_subject_name
#define X509_get_subject_name(___a) (_dash_tls_v4 ? LP1(0x2130, X509_NAME *, X509_get_subject_name , const X509 *, ___a, a0, , AMISSL_BASE_NAME) : LP1(0x2b32, X509_NAME *, X509_get_subject_name , const X509 *, ___a, a0, , AMISSL_BASE_NAME))
#undef X509_verify_cert
#define X509_verify_cert(___ctx) (_dash_tls_v4 ? LP1(0x2418, int, X509_verify_cert , X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME) : LP1(0x2e44, int, X509_verify_cert , X509_STORE_CTX *, ___ctx, a0, , AMISSL_BASE_NAME))
#undef X509_verify_cert_error_string
#define X509_verify_cert_error_string(___n) (_dash_tls_v4 ? LP1(0x1ce6, const char *, X509_verify_cert_error_string , long, ___n, d0, , AMISSL_BASE_NAME) : LP1(0x2664, const char *, X509_verify_cert_error_string , long, ___n, d0, , AMISSL_BASE_NAME))
#undef d2i_SSL_SESSION
#define d2i_SSL_SESSION(___a, ___pp, ___length) (_dash_tls_v4 ? LP3(0x1926, SSL_SESSION *, d2i_SSL_SESSION , SSL_SESSION **, ___a, a0, const unsigned char **, ___pp, a1, long, ___length, d0, , AMISSL_BASE_NAME) : LP3(0x21d8, SSL_SESSION *, d2i_SSL_SESSION , SSL_SESSION **, ___a, a0, const unsigned char **, ___pp, a1, long, ___length, d0, , AMISSL_BASE_NAME))
#undef i2d_SSL_SESSION
#define i2d_SSL_SESSION(___in, ___pp) (_dash_tls_v4 ? LP2(0x18fc, int, i2d_SSL_SESSION , const SSL_SESSION *, ___in, a0, unsigned char **, ___pp, a1, , AMISSL_BASE_NAME) : LP2(0x21ae, int, i2d_SSL_SESSION , const SSL_SESSION *, ___in, a0, unsigned char **, ___pp, a1, , AMISSL_BASE_NAME))

#endif
