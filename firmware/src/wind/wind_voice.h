/* SPDX-License-Identifier: MPL-2.0 */
/* This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0. If a copy of the MPL
 * was not distributed with this file, You can obtain one at https://mozilla.org/MPL/2.0/. */
/* What the effects (wind_fx) need of Windsynth's voice, which the EVI fork doesn't carry: the sample rate. */
#pragma once

#define WV_SR 44117.647f               /* the FM-1's I2S rate (and the host's, for renders) */
