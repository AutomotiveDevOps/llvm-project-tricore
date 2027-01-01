//===- TriCoreTargetParserTest.cpp ----------------------------------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "llvm/TargetParser/TriCoreTargetParser.h"
#include "llvm/ADT/STLExtras.h"
#include "llvm/ADT/SmallVector.h"
#include "gtest/gtest.h"

using namespace llvm;

namespace {

TEST(TriCoreTargetParserTest, Arch) {
  EXPECT_EQ(TriCore::ArchKind::TC162, TriCore::parseArch("tc162"));
  EXPECT_EQ("tc162", TriCore::getArchName(TriCore::ArchKind::TC162));
  for (StringRef Name : {"", "TC162", "tc162p", "tc16", "tc161", "tc18"})
    EXPECT_EQ(TriCore::ArchKind::Invalid, TriCore::parseArch(Name)) << Name;
}

TEST(TriCoreTargetParserTest, CPU) {
  EXPECT_EQ("tc162p", TriCore::resolveCPU("tc162p"));
  EXPECT_EQ("tc162p", TriCore::resolveCPU("tc334"));
  EXPECT_EQ("tc162p", TriCore::resolveCPU("tc375"));
  EXPECT_EQ("tc162p", TriCore::resolveCPU("tc37x"));
  for (StringRef Name : {"", "generic", "tc162", "tc3xx", "tc3e7", "tc376",
                         "TC375", "tc275", "tc497"}) {
    EXPECT_EQ("", TriCore::resolveCPU(Name)) << Name;
    EXPECT_EQ(TriCore::ArchKind::Invalid, TriCore::getCPUArch(Name)) << Name;
  }
}

TEST(TriCoreTargetParserTest, Chip) {
  EXPECT_TRUE(TriCore::isChip("tc375"));
  EXPECT_FALSE(TriCore::isChip("tc37x"));
  EXPECT_FALSE(TriCore::isChip("tc162p"));
  EXPECT_FALSE(TriCore::isChip("tc376"));
}

TEST(TriCoreTargetParserTest, EveryListedNameResolves) {
  SmallVector<StringRef> Names;
  TriCore::fillValidCPUList(Names);
  EXPECT_TRUE(is_contained(Names, "tc162p"));
  for (StringRef Name : Names)
    EXPECT_EQ(TriCore::ArchKind::TC162, TriCore::getCPUArch(Name)) << Name;
}

} // namespace
