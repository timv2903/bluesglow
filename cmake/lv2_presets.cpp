// Bluesglow – writes the presets of the LV2 bundle (presets.ttl), after DPF has made its own
//
// DPF puts every control and every state into them. Choosing one in the preset list of the host would then
// set INTERFACE and INPUT back and clear the A/B slots. As in the plugin's own list, these stay as they are here
// (isGlobalParam()), and the plugin is told the name of the preset.
//
//   lv2_presets <bundle>/presets.ttl        (run by the build, see CMakeLists.txt)
#include "DistrhoPluginInfo.h"
#include "Presets.hpp"

#include <cstdio>
#include <locale>
#include <sstream>
#include <string>

using namespace bf;

int main(int argc, char** argv)
{
    if (argc != 2) { std::fprintf(stderr, "usage: lv2_presets <presets.ttl>\n"); return 2; }
    std::ostringstream t;
    t.imbue(std::locale::classic());   // a point in numbers, in every country
    t.precision(7);
    t << "@prefix lv2:   <http://lv2plug.in/ns/lv2core#> .\n"
         "@prefix pset:  <http://lv2plug.in/ns/ext/presets#> .\n"
         "@prefix owl:   <http://www.w3.org/2002/07/owl#> .\n"
         "@prefix rdfs:  <http://www.w3.org/2000/01/rdf-schema#> .\n"
         "@prefix state: <http://lv2plug.in/ns/ext/state#> .\n"
         "@prefix xsd:   <http://www.w3.org/2001/XMLSchema#> .\n\n"
         "<urn:distrho:preset>\n"
         "    a owl:DatatypeProperty ;\n"
         "    rdfs:label \"Plugin state key-value string pair\" ;\n"
         "    rdfs:domain state:State ;\n"
         "    rdfs:range xsd:string .\n";
    for (int i = 0; i < kNumPresets; ++i) {
        std::string name;
        for (const char* c = kPresets[i].name; *c; ++c) { if (*c == '"' || *c == '\\') name += '\\'; name += *c; }
        char number[8];
        std::snprintf(number, sizeof number, "%03d", i + 1);
        t << "\n<" DISTRHO_PLUGIN_URI "#preset" << number << ">\n"
             "    state:state [ <urn:distrho:preset> \"factory/" << name << "\" ] ;\n"
             "    lv2:port";
        const AmpParams p = factorySettings(i);
        bool first = true;
        for (int k = 0; k < static_cast<int>(kNumInputParams); ++k) {
            if (isGlobalParam(k)) continue;
            t << (first ? " " : " ,\n        ") << "[ lv2:symbol \"" << kParamInfo[k].symbol << "\" ; pset:value " << p[k] << " ]";
            first = false;
        }
        t << " .\n";
    }
    const std::string text = t.str();
    std::FILE* f = std::fopen(argv[1], "wb");
    const bool ok = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (!f || std::fclose(f) != 0 || !ok) { std::fprintf(stderr, "lv2_presets: cannot write %s\n", argv[1]); return 1; }
    return 0;
}
