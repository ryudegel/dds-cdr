// Copyright (c) 2026-2027 ryudegel. All rights reserved.
// SPDX-License-Identifier: LicenseRef-ryudegel-Proprietary
// See LICENSE for personal study rights and restrictions on use and distribution.
bool core_check();
bool serialization_check();
int main() { return core_check() && serialization_check() ? 0 : 1; }
