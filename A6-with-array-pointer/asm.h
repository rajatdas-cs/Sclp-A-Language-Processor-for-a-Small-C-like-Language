#ifndef ASM_H
#define ASM_H

#include <map>
#include <ostream>
#include <string>
#include <vector>
#include "ast.h"
#include "rtl.h"

using namespace std;

class AsmGenerator {
public:
    void generate(ProgramNode* program, const RTLGenerator& rtl);
    void print(ostream& out) const;

private:
    struct FrameLayout {
        int frameSize = 8;
        map<string, string> slots;
    };

    struct GlobalEntry {
        string name;       // name with trailing _
        DataType type;     // scalar type, or TYPE_INT for arrays
        bool isArray = false;
        int  byteSize = 4; // total bytes (elemSize * count for arrays)
    };

    vector<string> lines_;
    vector<GlobalEntry> globals_;
    map<string, FrameLayout> frames_;

    static bool isFloatReg(const string& reg);
    static bool isHeaderLabel(const string& label);
    static bool isStemp(const string& name);

    string resolveLocation(const string& proc, const string& operand) const;
    void buildLayouts(ProgramNode* program, const RTLGenerator& rtl);
    void emitDataSection(const RTLGenerator& rtl);
    void emitProcedure(const string& procLabel, const vector<RTLInstr>& body);
};

#endif // ASM_H
