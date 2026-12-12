#include <doctest.h>

#include "Aquila/Foundation/Serialization/BinaryReader.h"
#include "Aquila/Foundation/Serialization/BinaryWriter.h"

using namespace Aquila::Foundation;

TEST_SUITE("Binary serialization") {
	TEST_CASE("what the writer writes the reader reads back in the same order") {
		BinaryWriter writer;
		writer.u8(7);
		writer.u32(123456);
		writer.u64(1ULL << 40U);
		writer.f32(0.25F);
		writer.string("brick wall");
		const std::vector<Uint32> indices = { 0, 1, 2, 2, 3, 0 };
		writer.array(std::span<const Uint32>(indices));

		BinaryReader reader(writer.data());
		Uint8 small = 0;
		Uint32 medium = 0;
		Uint64 large = 0;
		F32 real = 0.F;
		std::string text;
		std::vector<Uint32> read_indices;
		REQUIRE(reader.u8(small));
		REQUIRE(reader.u32(medium));
		REQUIRE(reader.u64(large));
		REQUIRE(reader.f32(real));
		REQUIRE(reader.string(text));
		REQUIRE(reader.array(read_indices));
		CHECK(small == 7);
		CHECK(medium == 123456);
		CHECK(large == 1ULL << 40U);
		CHECK(real == 0.25F);
		CHECK(text == "brick wall");
		CHECK(read_indices == indices);
		CHECK(reader.remaining() == 0);
	}

	TEST_CASE("reading past the end fails instead of reading garbage") {
		BinaryWriter writer;
		writer.string("long enough");
		std::vector<Uint8> cut = writer.take();
		cut.resize(cut.size() - 3);

		BinaryReader reader(cut);
		std::string text;
		CHECK_FALSE(reader.string(text));

		BinaryReader empty({});
		Uint32 value = 0;
		CHECK_FALSE(empty.u32(value));
	}

	TEST_CASE("an array count larger than the data fails") {
		BinaryWriter writer;
		writer.u32(1000);
		writer.u32(5);
		BinaryReader reader(writer.data());
		std::vector<Uint32> values;
		CHECK_FALSE(reader.array(values));
	}
}
