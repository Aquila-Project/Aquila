#ifndef AQUILA_FOUNDATION_BINARY_WRITER_H
#define AQUILA_FOUNDATION_BINARY_WRITER_H

#include "Aquila/Foundation/PrimitiveTypes.h"

namespace Aquila::Foundation {

/// Appends values to a byte buffer in the machine's byte order (little endian on every platform the engine builds
/// for). BinaryReader reads them back in the same order.
class BinaryWriter {
  public:
	void u8(Uint8 value);
	void u32(Uint32 value);
	void u64(Uint64 value);
	void f32(F32 value);
	/// Its length as a u32, then its characters.
	void string(std::string_view text);
	void bytes(const void *data, Usize size);

	/// The value's bytes as they are in memory. Only for plain data (vectors, quaternions, enums).
	template <typename T> void value(const T &value) {
		static_assert(std::is_trivially_copyable_v<T>);
		bytes(&value, sizeof(T));
	}

	/// The count as a u32, then every element's bytes. Only for plain data (vertices, indices, pixels).
	template <typename T> void array(std::span<const T> values) {
		static_assert(std::is_trivially_copyable_v<T>);
		u32(static_cast<Uint32>(values.size()));
		bytes(values.data(), values.size_bytes());
	}

	[[nodiscard]] const std::vector<Uint8> &data() const { return m_data; }
	[[nodiscard]] std::vector<Uint8> take() { return std::move(m_data); }

  private:
	std::vector<Uint8> m_data;
};

}

#endif
