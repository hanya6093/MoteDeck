#include "platform/windows/device/paired/property_names.h"

namespace motedeck::device::paired_detail {
namespace {

using winrt::hstring;
using winrt::Windows::Foundation::Collections::IIterable;
using winrt::Windows::Foundation::Collections::IIterator;
using Names = std::array<hstring, std::tuple_size_v<PropertyNames>>;

class PropertyIterator : public winrt::implements<PropertyIterator, IIterator<hstring>> {
public:
    explicit PropertyIterator(const Names& names) : m_names(names) {}

    hstring Current() const
    {
        if (!HasCurrent()) {
            throw winrt::hresult_out_of_bounds();
        }
        return m_names[m_index];
    }

    bool HasCurrent() const noexcept { return m_index < m_names.size(); }

    bool MoveNext() noexcept
    {
        if (HasCurrent()) {
            ++m_index;
        }
        return HasCurrent();
    }

    std::uint32_t GetMany(winrt::array_view<hstring> values)
    {
        std::uint32_t count = 0;
        while (count < values.size() && HasCurrent()) {
            values[count] = m_names[m_index];
            ++count;
            ++m_index;
        }
        return count;
    }

private:
    Names m_names;
    std::size_t m_index = 0;
};

class PropertyIterable : public winrt::implements<PropertyIterable, IIterable<hstring>> {
public:
    explicit PropertyIterable(const PropertyNames& names) : m_names{hstring(names[0]), hstring(names[1])} {}

    IIterator<hstring> First() const { return winrt::make<PropertyIterator>(m_names); }

private:
    Names m_names;
};

} // namespace

IIterable<hstring> makePropertyNames(const PropertyNames& names)
{
    // The async enumeration owns an iterable of two strings without moving an MSVC Debug vector.
    return winrt::make<PropertyIterable>(names);
}

} // namespace motedeck::device::paired_detail
