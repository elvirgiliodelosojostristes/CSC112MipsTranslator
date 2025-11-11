#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define maxVars 120
#define maxinstr 20

typedef struct {
    char opcode[10];
    char funct[10];
    char name[20];
    char sa[10];
} instruction;

typedef struct {
    char name[32];
    int reg_index;
} Var;

Var vars[maxVars];
instruction instructions[maxinstr];
int varCount = 0;
int instrCount = 0;


// Variable register lookup

int findVarReg(const char *name) {
    for (int i = 0; i < varCount; i++) {
        if (strcmp(vars[i].name, name) == 0)
            return vars[i].reg_index;
    }
    return -1; // not found
}

int declareVar(const char *name) {
    // prevent redeclaration
    if (findVarReg(name) != -1) {
        printf("Error: variable '%s' already declared.\n", name);
        return findVarReg(name);
    }

    strcpy(vars[varCount].name, name);
    vars[varCount].reg_index = varCount + 1;
    return vars[varCount++].reg_index;
}

int ensureDeclared(const char *name, int linenum) {
    int reg = findVarReg(name);
    if (reg == -1)
        printf("Error on line %d: undeclared variable '%s'.\n", linenum, name);
    return reg;
}

// Semicolon check

int checkSemicolon(const char *line, int linenum) {
    int len = strlen(line);
    if (len == 0) return 1;

    // Remove leading/trailing whitespace for accurate check
    int start = 0;
    while(isspace(line[start])) start++;
    int end = len - 1;
    while(end >= 0 && isspace(line[end])) end--;

    if (line[end] != ';') {
        printf("Error on line %d: missing semicolon.\n", linenum);
        return 0;
    }
    return 1;
}



// Binary append helper

void appendBinary(char *buffer, int value, int bits) {
    for (int i = bits - 1; i >= 0; i--) {
        char bit = ((value >> i) & 1) ? '1' : '0';
        strncat(buffer, &bit, 1);
    }
}


// Build R-type binary string

void buildRTypeBinary(instruction *inst, int rs, int rt, int rd, char *out) {
    out[0] = '\0';
    strcat(out, inst->opcode);
    appendBinary(out, rs, 5);
    appendBinary(out, rt, 5);
    appendBinary(out, rd, 5);
    strcat(out, inst->sa);
    strcat(out, inst->funct);
}


// Build I-type binary string

void buildITypeBinary(instruction *inst, int rs, int rt, int imm, char *out) {
    out[0] = '\0';
    strcat(out, inst->opcode);
    appendBinary(out, rs, 5);
    appendBinary(out, rt, 5);
    appendBinary(out, imm & 0xFFFF, 16);
}


// Convert binary string to hex

void binToHex(const char *bin, char *hexOut) {
    unsigned long value = strtoul(bin, NULL, 2);
    sprintf(hexOut, "%08lX", value);
}


// Instruction lookup

instruction *getInstruction(const char *name) {
    for (int i = 0; i < instrCount; i++) {
        if (strcmp(instructions[i].name, name) == 0)
            return &instructions[i];
    }
    return NULL;
}


// Add instruction definition

void addInstruction(const char *name, const char *opcode, const char *funct, const char *sa) {
    strcpy(instructions[instrCount].name, name);
    strcpy(instructions[instrCount].opcode, opcode);
    strcpy(instructions[instrCount].funct, funct);
    strcpy(instructions[instrCount].sa, sa);
    instrCount++;
}


// LUT initialization

void initLut(){
    addInstruction("daddu", "000000", "101101", "00000"); // Add Unsigned
    addInstruction("dsubu", "000000", "101111", "00000"); // Subtract Unsigned
    addInstruction("dmul",  "000000", "011100", "00000"); // Multiply (stores result in destination register)
    addInstruction("ddiv",  "000000", "011110", "00000"); // Divide (stores result in HI/LO)
    addInstruction("daddiu","011001", "------", "------"); // Add Immediate Unsigned
}


// MAIN TRANSLATION LOGIC

void translateLine(char *line, int linenum) {
    char left[32], op1[32], op2[32], op[4];
    int value;

    char bin[128];
    char hex[32];

    // Variable declaration
    if (strncmp(line, "int", 3) == 0) {
        char *start_vars = line + 3;
        // Skip any spaces/tabs immediately following "int"
        while (*start_vars == ' ' || *start_vars == '\t') start_vars++;
        
        // If there are variables declared after "int"
        if (*start_vars != '\0') {
            char *tok = strtok(start_vars, ", \t\n"); 
            while (tok != NULL) {
                // Trim potential leading/trailing spaces leftover by sscanf/strtok
                char *p = tok;
                while (*p && isspace(*p)) p++;
                char *end = p + strlen(p) - 1;
                while (end > p && isspace(*end)) *end-- = '\0';

                if (strlen(p) > 0) {
                    int reg = declareVar(p);
                    if (reg != -1)
                        printf("line %d: declared int %s assigned to r%d\n", linenum, p, reg);
                }
                tok = strtok(NULL, ", \t\n");
            }
        } else {
            // Case where input was "int;" and line becomes "int"
            printf("line %d:empty variable declaration (no variables found after 'int').\n", linenum);
        }
        return;
    }


    // a = 2 * b (Immediate * Variable)
    if (sscanf(line, "%s = %d * %s", left, &value, op1) == 3) {
        int rd = ensureDeclared(left, linenum);
        int rt = ensureDeclared(op1, linenum);
        if (rd == -1 || rt == -1) return;
        int temp = 31; // Use r31 as temporary register

        printf("line %d: %s = %d * %s\n", linenum, left, value, op1);

        instruction *addiu = getInstruction("daddiu");
        buildITypeBinary(addiu, 0, temp, value, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0, %d\n",addiu->name, temp, value);
        printf("Binary: %s\nHex: %s\n", bin, hex);

        instruction *mul = getInstruction("dmul");
        buildRTypeBinary(mul, temp, rt, rd, bin); // dmul rd, rs, rt -> rd = rs * rt
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r%d, r%d\n",mul->name, rd, temp, rt);
        printf("Binary: %s\nHex: %s\n", bin, hex);
        return;
    }

    // a = b * 2 (Variable * Immediate)
    if (sscanf(line, "%s = %s * %d", left, op1, &value) == 3) {
        int rd = ensureDeclared(left, linenum);
        int rs = ensureDeclared(op1, linenum);
        if (rd == -1 || rs == -1) return;
        int temp = 31;

        printf("line %d: %s = %s * %d\n", linenum, left, op1, value);

        instruction *addiu = getInstruction("daddiu");
        buildITypeBinary(addiu, 0, temp, value, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0, %d\n",addiu->name, temp, value);
        printf("Binary: %s\nHex: %s\n", bin, hex);

        instruction *mul = getInstruction("dmul");
        buildRTypeBinary(mul, rs, temp, rd, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r%d, r%d\n",mul->name, rd, rs, temp);
        printf("Binary: %s\nHex: %s\n", bin, hex);
        return;
    }

    // a = b / 2 (Variable / Immediate)
    if (sscanf(line, "%s = %s / %d", left, op1, &value) == 3) {
        int rd = ensureDeclared(left, linenum);
        int rs = ensureDeclared(op1, linenum);
        if (rd == -1 || rs == -1) return;
        int temp = 31;

        printf("line %d: %s = %s / %d\n", linenum, left, op1, value);

        instruction *addiu = getInstruction("daddiu");
        buildITypeBinary(addiu, 0, temp, value, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0, %d\n",addiu->name, temp, value);
        printf("Binary: %s\nHex: %s\n", bin, hex);

        instruction *div = getInstruction("ddiv");
    
        buildRTypeBinary(div, rs, temp, 0, bin); 
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0, r%d\n",div->name, rs, temp);
        printf("Binary: %s\nHex: %s\n", bin, hex);
        return;
    }

    // a = 2 / b (Immediate / Variable)
    if (sscanf(line, "%s = %d / %s", left, &value, op1) == 3) {
        int rd = ensureDeclared(left, linenum);
        int rt = ensureDeclared(op1, linenum);
        if (rd == -1 || rt == -1) return;
        int temp = 31;

        printf("line %d: %s = %d / %s\n", linenum, left, value, op1);

        instruction *addiu = getInstruction("daddiu");
        buildITypeBinary(addiu, 0, temp, value, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0, %d\n",addiu->name, temp, value);
        printf("Binary: %s\nHex: %s\n", bin, hex);

        instruction *div = getInstruction("ddiv");
        buildRTypeBinary(div, temp, rt, 0, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0 r%d\n",div->name, temp, rt);
        printf("Binary: %s\nHex: %s\n", bin, hex);
        return;
    }

    // Standard arithmetic a = b + c
    
    if (sscanf(line, "%s = %s %s %s", left, op1, op, op2) == 4) {
        int rd = ensureDeclared(left, linenum);
        int rs = ensureDeclared(op1, linenum);
        int rt = ensureDeclared(op2, linenum);
        if (rd == -1 || rs == -1 || rt == -1) return;

        instruction *inst = NULL;

        if (strcmp(op, "+") == 0) inst = getInstruction("daddu");
        else if (strcmp(op, "-") == 0) inst = getInstruction("dsubu");
        else if (strcmp(op, "*") == 0) inst = getInstruction("dmul");
        else if (strcmp(op, "/") == 0) inst = getInstruction("ddiv");

        if (inst != NULL) {
            printf("line %d: %s = %s %s %s\n", linenum, left, op1, op, op2);
            // MIPS R-Type instructions are: rd, rs, rt (rd = rs op rt)
            buildRTypeBinary(inst, rs, rt, rd, bin);
            binToHex(bin, hex);

            printf("MIPS: %s r%d, r%d, r%d\n", inst->name, rd, rs, rt);
            printf("Binary: %s\nHex: %s\n", bin, hex);
        }
        return;
    }

    // Immediate assignment
    
    if (sscanf(line, "%s = %d", left, &value) == 2) {
        int rd = ensureDeclared(left, linenum);
        if (rd == -1) return;

        instruction *inst = getInstruction("daddiu");

        printf("line %d: %s = %d\n", linenum, left, value);

        // daddiu rt, rs, imm (rt = rs + imm). Using r0 for rs.
        buildITypeBinary(inst, 0, rd, value, bin);
        binToHex(bin, hex);

        printf("MIPS: %s r%d, r0, %d\n",inst->name, rd, value);
        printf("Binary: %s\nHex: %s\n", bin, hex);
        return;
    }

    printf("line %d: (unrecognized) %s\n", linenum, line);
}

int main() {

    initLut();

    FILE *fp = fopen("code.txt", "r");
    if (!fp) {
        printf("Error: code.txt not found.\n");
        return 1;
    }

    char line[256];
    int linenum = 1;
    while (fgets(line, sizeof(line), fp)) {
        line[strcspn(line, "\n")] = 0;
        
        // Trim leading/trailing whitespace
        int start = 0;
        while(isspace(line[start])) start++;
        char *end = line + strlen(line) - 1;
        while(end > line && isspace(*end)) end--;
        *(end + 1) = '\0';
        memmove(line, line + start, strlen(line) - start + 1);


        if (strlen(line) == 0) continue;
        
        // 1. Check for semicolon
        if (!checkSemicolon(line, linenum)) {
            linenum++;
            continue;
        }

        // 2. Remove semicolon for processing
        int len = strlen(line);
        if (len > 0 && line[len - 1] == ';') {
            line[len - 1] = '\0';
        }
        
        translateLine(line, linenum++);
        printf("\n");
    }

    fclose(fp);
    return 0;
}