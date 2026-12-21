#pragma once
#include <charconv>
#include <cmath>
#include <optional>
#include <string_view>

inline std::optional<float> parseParameterEntry(std::string_view input,float scale,float minimum,float maximum)
{
    if(input.empty()||!std::isfinite(scale)||scale<=0)return std::nullopt;
    if(input.front()=='+')input.remove_prefix(1);
    if(input.empty())return std::nullopt;
    float value=0;
    const auto* end=input.data()+input.size();
    const auto parsed=std::from_chars(input.data(),end,value);
    if(parsed.ec!=std::errc()||parsed.ptr!=end||!std::isfinite(value))return std::nullopt;
    value/=scale;
    if(!std::isfinite(value)||value<minimum||value>maximum)return std::nullopt;
    return value;
}
