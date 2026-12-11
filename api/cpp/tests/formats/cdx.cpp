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

#include <gtest/gtest.h>

#include <IndigoException.h>
#include <IndigoMolecule.h>
#include <IndigoSession.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <string>
#include <string_view>

using namespace indigo_cpp;

namespace
{
    void appendWord(std::string& data, uint16_t value)
    {
        data.push_back(static_cast<char>(value & 0xff));
        data.push_back(static_cast<char>(value >> 8));
    }

    void appendObject(std::string& data, uint16_t tag, uint16_t id)
    {
        appendWord(data, tag);
        appendWord(data, id);
        appendWord(data, 0);
    }

    std::string labelDocument()
    {
        std::string data = "VjCD0100";
        data.append("\x04\x03\x02\x01", 4);
        data.append(10, '\0');
        appendObject(data, 0x8000, 0); // Document
        appendObject(data, 0x8001, 1); // Page
        appendObject(data, 0x8003, 2); // Fragment
        appendObject(data, 0x8004, 3); // Node
        appendObject(data, 0x8006, 4); // Text object
        appendWord(data, 0x0700);      // Text property
        return data;
    }

    std::string textPayload(std::initializer_list<uint16_t> offsets, std::string_view text)
    {
        std::string payload;
        appendWord(payload, static_cast<uint16_t>(offsets.size()));
        for (const auto offset : offsets)
        {
            appendWord(payload, offset);
            payload.append(8, '\0'); // Font, face, size, and color
        }
        payload.append(text);
        return payload;
    }

    std::string documentWithLabel(const std::string& payload, bool extended = false)
    {
        auto data = labelDocument();
        if (extended)
            appendWord(data, 0xffff);
        appendWord(data, static_cast<uint16_t>(payload.size()));
        if (extended)
            appendWord(data, 0);
        data += payload;
        data.append(10, '\0'); // End the five objects.
        return data;
    }

    class CDX : public testing::Test
    {
    protected:
        ~CDX() override
        {
            std::error_code error;
            std::filesystem::remove(_path, error);
        }

        IndigoMolecule load(const std::string& data) const
        {
            std::ofstream file;
            file.exceptions(std::ios::failbit | std::ios::badbit);
            file.open(_path, std::ios::binary);
            file.write(data.data(), static_cast<std::streamsize>(data.size()));
            file.close();
            return _session->loadMoleculeFromFile(_path.string());
        }

        void expectError(const std::string& data, const char* message) const
        {
            EXPECT_THROW(
                {
                    try
                    {
                        load(data);
                    }
                    catch (const IndigoException& error)
                    {
                        EXPECT_STREQ(error.what(), message);
                        throw;
                    }
                },
                IndigoException);
        }

    private:
        const IndigoSessionPtr _session = IndigoSession::create();
        const std::filesystem::path _path =
            std::filesystem::temp_directory_path() / ("indigo-cdx-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + ".cdx");
    };
}

TEST_F(CDX, LoadsAtomLabels)
{
    EXPECT_EQ("Cl", load(documentWithLabel(textPayload({}, "Cl"))).smiles());
    EXPECT_EQ("Cl", load(documentWithLabel(textPayload({0}, "Cl"), true)).smiles());
    EXPECT_EQ("Cl", load(documentWithLabel(textPayload({0, 1}, "Cl"))).smiles());
    EXPECT_EQ("Cl", load(documentWithLabel(textPayload({0, 2}, "Cl"))).smiles());
}

TEST_F(CDX, RejectsTruncatedProperty)
{
    const auto prefix = labelDocument();
    expectError(prefix, "CDX element: truncated CDX property length");

    auto data = prefix;
    appendWord(data, 0xffff);
    appendWord(data, 4);
    expectError(data, "CDX element: truncated CDX extended property length");

    data = prefix;
    appendWord(data, 4);
    data += textPayload({}, "");
    expectError(data, "CDX element: truncated CDX property payload");
}

TEST_F(CDX, RejectsTruncatedTextLayout)
{
    expectError(documentWithLabel(""), "CDX property: truncated CDX string style count");
    expectError(documentWithLabel(std::string(1, '\0')), "CDX property: truncated CDX string style count");
    auto payload = textPayload({0}, "");
    payload.pop_back();
    expectError(documentWithLabel(payload), "CDX property: truncated CDX string style table");
}

TEST_F(CDX, RejectsInvalidStyleOffsets)
{
    expectError(documentWithLabel(textPayload({3}, "Cl")), "CDX property: invalid CDX text style offset");
    expectError(documentWithLabel(textPayload({0, 3}, "Cl")), "CDX property: invalid CDX text style offset");
    expectError(documentWithLabel(textPayload({1, 0}, "Cl")), "CDX property: invalid CDX text style offset");
}
