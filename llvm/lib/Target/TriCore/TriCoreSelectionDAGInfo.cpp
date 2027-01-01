//===-- TriCoreSelectionDAGInfo.cpp - TriCore selection nodes -------------===//
//
// Part of the LLVM Project, under the Apache License v2.0 with LLVM Exceptions.
// See https://llvm.org/LICENSE.txt for license information.
// SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
//
//===----------------------------------------------------------------------===//

#include "TriCoreSelectionDAGInfo.h"

#define GET_SDNODE_DESC
#include "TriCoreGenSDNodeInfo.inc"

using namespace llvm;

TriCoreSelectionDAGInfo::TriCoreSelectionDAGInfo()
    : SelectionDAGGenTargetInfo(TriCoreGenSDNodeInfo) {}
