#ifndef AQUILA_FOUNDATION_BINARY_READER_H
#define AQUILA_FOUNDATION_BINARY_READER_H

#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Foundation {

/// Reads back what a BinaryWriter wrote, in the same order. Every read returns false instead of reading past the end,
/// so a truncated or foreign file is a failed read, never a crash.
///
/// @code
/// BinaryReader reader(bytes);
/// Uint32 count = 0;
/// std::string name;
/// if (!reader.u32(count) || !reader.string(name)) {
/// 	return std::nullopt;
/// }
/// @endcode
class BinaryReader {
  public:
	explicit BinaryReader(std::span<const Uint8> data) : m_data(data) {}

	[[nodiscard]] bool u8(Uint8 &out);
	[[nodiscard]] bool u32(Uint32 &out);
	[[nodiscard]] bool u64(Uint64 &out);
	[[nodiscard]] bool f32(F32 &out);
	[[nodiscard]] bool string(std::string &out);
	[[nodiscard]] bool bytes(void *out, Usize size);

	/// Reads what BinaryWriter::value wrote.
	template <typename T> [[nodiscard]] bool value(T &out) {
		static_assert(std::is_trivially_copyable_v<T>);
		return bytes(&out, sizeof(T));
	}

	/// Reads what BinaryWriter::array wrote.
	template <typename T> [[nodiscard]] bool array(std::vector<T> &out) {
		static_assert(std::is_trivially_copyable_v<T>);
		Uint32 count = 0;
		if (!u32(count) || count > remaining() / sizeof(T)) {
			return false;
		}
		out.resize(count);
		return bytes(out.data(), count * sizeof(T));
	}

	/// What's left after the last read, without copying.
	[[nodiscard]] std::span<const Uint8> rest() const { return m_data.subspan(m_offset); }
	[[nodiscard]] Usize remaining() const { return m_data.size() - m_offset; }

  private:
	std::span<const Uint8> m_data;
	Usize m_offset = 0;
};

}

#endif
