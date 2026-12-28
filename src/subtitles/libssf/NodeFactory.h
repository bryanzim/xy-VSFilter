/*
 *	Copyright (C) 2003-2006 Gabest
 *	http://www.gabest.org
 *
 *  This Program is free software; you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation; either version 2, or (at your option)
 *  any later version.
 *
 *  This Program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with GNU Make; see the file COPYING.  If not, write to
 *  the Free Software Foundation, 675 Mass Ave, Cambridge, MA 02139, USA.
 *  http://www.gnu.org/copyleft/gpl.html
 *
 */

#pragma once

#include "Node.h"

namespace ssf
{
    class NodeFactory
    {
        Reference* m_root;
        StringMapW<Node*> m_nodes;
        CAtlList<CStringW> m_newnodes;
        bool m_predefined;

        std::uint64_t m_counter;
        CStringW GenName();

    public:
        explicit NodeFactory();
        virtual ~NodeFactory();

        virtual void RemoveAll();

        void SetPredefined(const bool predefined) { m_predefined = predefined; }

        void Commit();
        void Rollback();

        Reference* CreateRootRef();
        [[nodiscard]] Reference* GetRootRef() const;
        Reference* CreateRef(Definition* const pParentDef);
        Definition* CreateDef(Reference* const pParentRef = nullptr, const CStringW type = L"", CStringW name = L"", const NodePriority priority = PNormal);
        [[nodiscard]] Definition* GetDefByName(CStringW name) const;
        void GetNewDefs(CAtlList<Definition*>& defs);

        void Dump(OutputStream& s) const;
    };
}
