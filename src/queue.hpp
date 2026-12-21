#pragma once
#include <array>
#include <string>
#include <istream>
#include <vector>
namespace fw {
struct Test { std::string name, data; };
inline std::vector<Test> read(std::istream& in) {
    std::vector<Test> out;
    for (auto part : {"Free","One","F-1","F1","F-16","F16","Base"}) {
        Test t;
        if (!(in >> t.name >> t.data) || t.name != std::string("FW174")+part ||
            !t.data.starts_with("H4sI") || t.data.size()<64 || t.data.size()>32000 ||
            t.data.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_=")!=std::string::npos) return {};
        out.push_back(t);
    }
    std::string extra;
    if (in>>extra) return {};
    return out;
}
inline bool result(std::string const& json,std::string const& name) {
    auto last=json.find_last_not_of(" \n\t\r");
    return last!=std::string::npos && json[last]=='}' &&
        json.find("\"level\": \""+name+"\"")!=std::string::npos &&
        json.find("\"marks\":")!=std::string::npos &&
        json.find("\"measured\":")!=std::string::npos;
}
}
