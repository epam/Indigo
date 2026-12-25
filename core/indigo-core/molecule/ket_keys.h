/****************************************************************************
 * Copyright (C) from 2009 to Present EPAM Systems.
 *
 * This file is part of Indigo toolkit.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 ***************************************************************************/

#ifndef __ket_keys__
#define __ket_keys__

#include <cstring>

#include "molecule/molecule_sgroups.h"

// Field names of the KET wire format, shared by its readers and writers.
// Covers the document version, haptic bonds and S-groups; the rest of the vocabulary is still inline.
//
// A KetKey prefix marks a JSON key. Names without it are KET *values*, in the style
// of KetConnectionSingle / KetConnectionHydro (monomers_defs.h). The prefix also
// keeps both apart from the Ket* classes of ket_objects.h - KetKeyEndpoint1 cannot
// be mistaken for KetConnectionEndPoint.

namespace indigo
{
    // On the document object, next to "root".
    inline constexpr const char* KetKeyKetVersion = "ket_version";

    // Generic keys: each is spelled the same wherever it appears, but says nothing
    // about what the object around it is. "type" alone distinguishes a molecule
    // node from an rgroup, a monomerTemplate, a query component and an atom list.
    inline constexpr const char* KetKeyType = "type";
    inline constexpr const char* KetKeyId = "id";
    inline constexpr const char* KetKeyAtoms = "atoms";

    // Connections of the root.
    inline constexpr const char* KetKeyConnections = "connections";
    // A haptic connection is discriminated by KetKeyType, the monomer ones carry
    // this key instead (KET-CONTRACT.md §5.1). Reading the wrong one silently skips
    // the connection.
    inline constexpr const char* KetKeyConnectionType = "connectionType";
    inline constexpr const char* KetConnectionHaptic = "haptic"; // value of KetKeyType

    inline constexpr const char* KetKeyEndpoint1 = "endpoint1";
    inline constexpr const char* KetKeyEndpoint2 = "endpoint2";
    inline constexpr const char* KetKeyMoleculeId = "moleculeId";
    inline constexpr const char* KetKeyAtomId = "atomId";
    inline constexpr const char* KetKeyAttachmentGroupId = "attachmentGroupId";

    // Attachment groups, declared by a molecule node; a group object uses the
    // generic KetKeyId and KetKeyAtoms above.
    inline constexpr const char* KetKeyAttachmentGroups = "attachmentGroups";

    // On an atom and on an attachment group alike; a group omits a value of 0.
    inline constexpr const char* KetKeyCharge = "charge";
    inline constexpr const char* KetKeyRadical = "radical";

    // On an atom. KetKeyImplicitHCount is a constraint on a query molecule and the
    // hydrogen count itself on any other.
    inline constexpr const char* KetKeyExplicitValence = "explicitValence";
    inline constexpr const char* KetKeyImplicitHCount = "implicitHCount";

    // S-groups of a molecule node. An S-group uses the generic KetKeyType, KetKeyId and
    // KetKeyAtoms above; its type is a name of the S-group type table, spelled exactly.
    inline constexpr const char* KetKeySGroups = "sgroups";
    inline constexpr const char* KetKeyBonds = "bonds";
    inline constexpr const char* KetKeyParentId = "parentId";
    inline constexpr const char* KetKeyConnectivity = "connectivity";
    inline constexpr const char* KetKeySubtype = "subtype";
    inline constexpr const char* KetKeyComponentOrder = "componentOrder";
    inline constexpr const char* KetKeyMultiplier = "mul";
    inline constexpr const char* KetSGroupQueryComponent = "queryComponent"; // value of KetKeyType, a query feature

    // The brackets of an S-group other than a data S-group or a query component. Each bracket carries its KetKeyType,
    // one of the names below; an absent bracket or type is square.
    inline constexpr const char* KetKeyBrackets = "brackets";
    inline constexpr const char* KetKeyOpening = "opening";
    inline constexpr const char* KetKeyClosing = "closing";
    inline constexpr const char* KetKeyBranch = "branch";

    inline bool ketTypeHasBrackets(int sg_type)
    {
        return sg_type != SGroup::SG_TYPE_DAT;
    }

    struct KetBracketType
    {
        int brk_style;
        const char* name;
    };
    inline constexpr KetBracketType KetBracketTypes[] = {
        {SGroup::BRACKET_STYLE_SQUARE, "square"}, {SGroup::BRACKET_STYLE_ROUND, "parenthetic"}, {SGroup::BRACKET_STYLE_CURLY, "curly"}};

    // -1 for a name outside the list
    inline int ketBracketStyle(const char* name)
    {
        for (const KetBracketType& type : KetBracketTypes)
        {
            if (std::strcmp(type.name, name) == 0)
                return type.brk_style;
        }
        return -1;
    }

    // nullptr for a style KET has no name for
    inline const char* ketBracketName(int brk_style)
    {
        for (const KetBracketType& type : KetBracketTypes)
        {
            if (type.brk_style == brk_style)
                return type.name;
        }
        return nullptr;
    }

    // The value of a data S-group, and what it belongs to.
    inline constexpr const char* KetKeyFieldData = "fieldData";
    inline constexpr const char* KetKeyContext = "context";

    // Since KET 2.1: the two objects of a data S-group, what its field is and how its value is shown, and their
    // fields. The values of fieldValueType, queryType and queryOperator are the names DataSGroup gives them; the
    // values of display and placement are the four below.
    inline constexpr const char* KetKeyDataFieldDescription = "dataFieldDescription";
    inline constexpr const char* KetKeyFieldName = "fieldName";
    inline constexpr const char* KetKeyFieldValueType = "fieldValueType";
    inline constexpr const char* KetKeyFieldUnits = "fieldUnits";
    inline constexpr const char* KetKeyQueryType = "queryType";
    inline constexpr const char* KetKeyQueryOperator = "queryOperator";
    inline constexpr const char* KetKeyDataDisplayInformation = "dataDisplayInformation";
    inline constexpr const char* KetKeyPosition = "position";
    inline constexpr const char* KetKeyX = "x";
    inline constexpr const char* KetKeyY = "y";
    inline constexpr const char* KetKeyDisplay = "display";
    inline constexpr const char* KetDisplayAttached = "ATTACHED";
    inline constexpr const char* KetDisplayDetached = "DETACHED";
    inline constexpr const char* KetKeyPlacement = "placement";
    inline constexpr const char* KetPlacementAbsolute = "ABSOLUTE";
    inline constexpr const char* KetPlacementRelative = "RELATIVE";
    inline constexpr const char* KetKeyDisplayUnits = "displayUnits";
    inline constexpr const char* KetKeyDisplayedChars = "displayedChars";
    inline constexpr const char* KetKeyFieldTag = "fieldTag";
    inline constexpr const char* KetKeyDaspPosition = "daspPosition";

    // Deprecated since KET 2.1, removed in KET 3.0: the keys of KET 2.0 on a data S-group for its field and its
    // display. A KET 2.1 document carries the same values in dataFieldDescription and dataDisplayInformation; the
    // comment after a key names its place there, and a key spelled as a field of an object is that field's name.
    inline constexpr const char* KetKeyFieldNameV2_0 = KetKeyFieldName;           // dataFieldDescription.fieldName
    inline constexpr const char* KetKeyFieldTypeV2_0 = "fieldType";               // dataFieldDescription.fieldUnits
    inline constexpr const char* KetKeyQueryTypeV2_0 = KetKeyQueryType;           // dataFieldDescription.queryType, IQ or absent
    inline constexpr const char* KetKeyQueryOpV2_0 = "queryOp";                   // dataFieldDescription.queryOperator, the molfile text
    inline constexpr const char* KetKeyXV2_0 = KetKeyX;                           // dataDisplayInformation.position.x
    inline constexpr const char* KetKeyYV2_0 = KetKeyY;                           // dataDisplayInformation.position.y
    inline constexpr const char* KetKeyPlacementV2_0 = KetKeyPlacement;           // dataDisplayInformation.placement, false for RELATIVE
    inline constexpr const char* KetKeyDisplayV2_0 = KetKeyDisplay;               // dataDisplayInformation.display, true for ATTACHED
    inline constexpr const char* KetKeyDataDetachedV2_0 = "dataDetached";         // dataDisplayInformation.display, read only
    inline constexpr const char* KetKeyDisplayedCharsV2_0 = KetKeyDisplayedChars; // dataDisplayInformation.displayedChars
    inline constexpr const char* KetKeyTagV2_0 = "tag";                           // dataDisplayInformation.fieldTag

    // The fragments of an R-group node.
    inline constexpr const char* KetKeyFragments = "fragments";

    // Not a key: the prefix a molecule node is referenced by, as in "mol0".
    inline constexpr const char* KetMoleculeRefPrefix = "mol";
}

#endif
