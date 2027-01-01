// SMART DDS - Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-SMART-DDS-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
#ifdef _WIN32
#define TEST_IMPORT __declspec(dllimport)
#else
#define TEST_IMPORT
#endif
extern "C" TEST_IMPORT int dds_consumer_check();
int main() { return dds_consumer_check(); }
