# Copyright (c) 2026  Joel Benway
# SPDX-License-Identifier: GPL-3.0-or-later
# Please see end of file for extended copyright information

"""Python bindings for the lob exterior ballistics library."""

from __future__ import annotations

from ._api import (
    Atmosphere,
    Builder,
    Context,
    DragFunction,
    ForwardRow,
    InverseRow,
    LobError,
    WindPoint,
    version,
)
from ._convert import (
    cm_to_in,
    deg_c_to_deg_f,
    deg_to_mil,
    deg_to_moa,
    fps_to_mps,
    ft_lbs_to_j,
    ft_to_in,
    ft_to_m,
    ft_to_yd,
    g_to_grain,
    in_to_cm,
    in_to_ft,
    in_to_mm,
    inch_to_deg,
    inch_to_mil,
    inch_to_moa,
    j_to_ft_lbs,
    kg_sq_m_to_pmsi,
    kg_to_grain,
    kn_to_mph,
    kph_to_mph,
    lbs_to_grain,
    m_to_ft,
    m_to_yd,
    mbar_to_in_hg,
    mil_to_deg,
    mil_to_inch,
    mil_to_iphy,
    mil_to_moa,
    mm_to_in,
    moa_to_deg,
    moa_to_inch,
    moa_to_iphy,
    moa_to_mil,
    mps_to_fps,
    ms_to_s,
    pa_to_in_hg,
    psi_to_in_hg,
    s_to_ms,
    s_to_us,
    us_to_s,
    yd_to_ft,
    yd_to_m,
)

__all__ = [
    "Atmosphere",
    "Builder",
    "Context",
    "DragFunction",
    "ForwardRow",
    "InverseRow",
    "LobError",
    "WindPoint",
    "cm_to_in",
    "deg_c_to_deg_f",
    "deg_to_mil",
    "deg_to_moa",
    "fps_to_mps",
    "ft_lbs_to_j",
    "ft_to_in",
    "ft_to_m",
    "ft_to_yd",
    "g_to_grain",
    "in_to_cm",
    "in_to_ft",
    "in_to_mm",
    "inch_to_deg",
    "inch_to_mil",
    "inch_to_moa",
    "j_to_ft_lbs",
    "kg_sq_m_to_pmsi",
    "kg_to_grain",
    "kn_to_mph",
    "kph_to_mph",
    "lbs_to_grain",
    "m_to_ft",
    "m_to_yd",
    "mbar_to_in_hg",
    "mil_to_deg",
    "mil_to_inch",
    "mil_to_iphy",
    "mil_to_moa",
    "mm_to_in",
    "moa_to_deg",
    "moa_to_inch",
    "moa_to_iphy",
    "moa_to_mil",
    "mps_to_fps",
    "ms_to_s",
    "pa_to_in_hg",
    "psi_to_in_hg",
    "s_to_ms",
    "s_to_us",
    "us_to_s",
    "version",
    "yd_to_ft",
    "yd_to_m",
]

# This file is part of lob.
#
# lob is free software: you can redistribute it and/or modify it under the
# terms of the GNU General Public License as published by the Free Software
# Foundation, either version 3 of the License, or (at your option) any later
# version.
#
# lob is distributed in the hope that it will be useful, but WITHOUT ANY
# WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR
# A PARTICULAR PURPOSE. See the GNU General Public License for more details.
#
# You should have received a copy of the GNU General Public License along with
# lob. If not, see <https://www.gnu.org/licenses/>.
