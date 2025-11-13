#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define maxVars 120
#define maxinstr 128
// Buffer sizes for safety
#define BIN_BUFFER_SIZE 128
#define HEX_OUT_SIZE 32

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

    if (varCount >= maxVars) {
        printf("Error: too many variables, cannot declare '%s'.\n", name);
        return -1;
    }
    snprintf(vars[varCount].name, sizeof(vars[varCount].name), "%s", name);
    vars[varCount].reg_index = varCount + 1;
    return vars[varCount++].reg_index;
}

int ensureDeclared(const char *name, int linenum) {
    int reg = findVarReg(name);
    if (reg == -1)
        printf("Error on line %d: undeclared variable '%s'.\n", linenum, name);
    return reg;
}

// Check if a string is a numeric literal
int isNumeric(const char *str) {
    if (str == NULL) return 0;
    size_t len = strlen(str);
    if (len == 0) return 0;
    size_t start = 0;
    if (str[0] == '-' || str[0] == '+') start = 1;
    if (start >= len) return 0;
    for (size_t i = start; i < len; i++) {
        if (!isdigit((unsigned char)str[i])) return 0;
    }
    return 1;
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
    size_t len = strlen(buffer);
    if (len + bits + 1 >= BIN_BUFFER_SIZE) {
        // Prevent overflow; truncate silently with a warning
        fprintf(stderr, "Warning: binary buffer overflow risk, truncating.\n");
        return;
    }
    for (int i = bits - 1; i >= 0; i--) {
        char bit = ((value >> i) & 1) ? '1' : '0';
        buffer[len++] = bit;
    }
    buffer[len] = '\0';
}


// Build R-type binary string

void buildRTypeBinary(instruction *inst, int rs, int rt, int rd, char *out) {
    out[0] = '\0';
    size_t pos = 0;
    pos += snprintf(out + pos, BIN_BUFFER_SIZE - pos, "%s", inst->opcode);
    appendBinary(out, rs, 5);
    appendBinary(out, rt, 5);
    appendBinary(out, rd, 5);
    pos = strlen(out);
    snprintf(out + pos, BIN_BUFFER_SIZE - pos, "%s%s", inst->sa, inst->funct);
}


// Build I-type binary string

void buildITypeBinary(instruction *inst, int rs, int rt, int imm, char *out) {
    out[0] = '\0';
    size_t pos = 0;
    pos += snprintf(out + pos, BIN_BUFFER_SIZE - pos, "%s", inst->opcode);
    appendBinary(out, rs, 5);
    appendBinary(out, rt, 5);
    appendBinary(out, imm & 0xFFFF, 16);
}


// Convert binary string to hex

void binToHex(const char *bin, char *hexOut) {
    const char *p = bin;
    size_t len = strlen(bin);
    if (len > 32) p = bin + (len - 32); // keep lower 32 bits
    unsigned long value = strtoul(p, NULL, 2);
    snprintf(hexOut, HEX_OUT_SIZE, "%08lX", value);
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
    if (instrCount >= maxinstr) {
        printf("Error: instruction table full, cannot add '%s'.\n", name);
        return;
    }
    snprintf(instructions[instrCount].name, sizeof(instructions[instrCount].name), "%s", name);
    snprintf(instructions[instrCount].opcode, sizeof(instructions[instrCount].opcode), "%s", opcode);
    snprintf(instructions[instrCount].funct, sizeof(instructions[instrCount].funct), "%s", funct);
    snprintf(instructions[instrCount].sa, sizeof(instructions[instrCount].sa), "%s", sa);
    instrCount++;
}


// LUT initialization

void initLut(){
    // Arithmetic Operations (R-type)
    addInstruction("daddu", "000000", "101101", "00000"); // Add Unsigned (64-bit)
    addInstruction("dsubu", "000000", "101111", "00000"); // Subtract Unsigned (64-bit)
    addInstruction("dmul",  "000000", "011100", "00000"); // Multiply (64-bit)
    addInstruction("ddiv",  "000000", "011110", "00000"); // Divide (64-bit, stores in HI/LO)
    addInstruction("addu",  "000000", "100001", "00000"); // Add Unsigned (32-bit)
    addInstruction("subu",  "000000", "100011", "00000"); // Subtract Unsigned (32-bit)
    addInstruction("mul",   "000000", "000010", "00000"); // Multiply (32-bit)
    addInstruction("div",   "000000", "011010", "00000"); // Divide (32-bit)
    
    // Arithmetic Immediate Operations (I-type)
    addInstruction("daddiu","011001", "------", "------"); // Add Immediate Unsigned (64-bit)
    addInstruction("addiu", "001000", "------", "------"); // Add Immediate Unsigned (32-bit)
    
    // Logical Operations (R-type)
    addInstruction("and",   "000000", "100100", "00000"); // Bitwise AND
    addInstruction("or",    "000000", "100101", "00000"); // Bitwise OR
    addInstruction("xor",   "000000", "100110", "00000"); // Bitwise XOR
    addInstruction("nor",   "000000", "100111", "00000"); // Bitwise NOR
    addInstruction("sll",   "000000", "000000", "00000"); // Shift Left Logical
    addInstruction("srl",   "000000", "000010", "00000"); // Shift Right Logical
    addInstruction("sra",   "000000", "000011", "00000"); // Shift Right Arithmetic
    
    // Comparison Operations (R-type)
    addInstruction("slt",   "000000", "101010", "00000"); // Set if Less Than
    addInstruction("sltu",  "000000", "101011", "00000"); // Set if Less Than Unsigned
    
    // Comparison Immediate (I-type)
    addInstruction("slti",  "001010", "------", "------"); // Set if Less Than Immediate
    addInstruction("sltiu", "001011", "------", "------"); // Set if Less Than Immediate Unsigned
    
    // Memory Operations (I-type)
    addInstruction("lw",    "100011", "------", "------"); // Load Word (32-bit)
    addInstruction("ld",    "110111", "------", "------"); // Load Doubleword (64-bit)
    addInstruction("sw",    "101011", "------", "------"); // Store Word (32-bit)
    addInstruction("sd",    "111111", "------", "------"); // Store Doubleword (64-bit)
    addInstruction("li",    "001111", "------", "------"); // Load Immediate
    
    // Control Flow (I-type / J-type)
    addInstruction("beq",   "000100", "------", "------"); // Branch if Equal
    addInstruction("bne",   "000101", "------", "------"); // Branch if Not Equal
    addInstruction("bgez",  "000001", "------", "00001"); // Branch if Greater or Equal Zero
    addInstruction("bgtz",  "000111", "------", "00000"); // Branch if Greater Than Zero
    addInstruction("blez",  "000110", "------", "00000"); // Branch if Less or Equal Zero
    addInstruction("bltz",  "000001", "------", "00000"); // Branch if Less Than Zero
    
    // Jump Operations (J-type)
    addInstruction("j",     "000010", "------", "------"); // Jump
    addInstruction("jal",   "000011", "------", "------"); // Jump and Link
    addInstruction("jr",    "000000", "001000", "00000"); // Jump Register
    addInstruction("jalr",  "000000", "001001", "00000"); // Jump and Link Register
    
    // Data Movement
    addInstruction("move",  "000000", "100101", "00000"); // Move (pseudo-instruction using OR)
    addInstruction("mfhi",  "000000", "010000", "00000"); // Move From HI
    addInstruction("mflo",  "000000", "010010", "00000"); // Move From LO
    addInstruction("mthi",  "000000", "010001", "00000"); // Move To HI
    addInstruction("mtlo",  "000000", "010011", "00000"); // Move To LO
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

    // Memory access: forms like `mem[b] = a` (store) or `a = mem[b]` (load)
    {
        char varName[32];
        char baseName[32];
        
        // Form: mem[base] = var  (store: sw var, 0(base))
        if (sscanf(line, "mem[%31[^]]] = %31s", baseName, varName) == 2) {
            int rt = ensureDeclared(varName, linenum);
            int rs = ensureDeclared(baseName, linenum);
            if (rt == -1 || rs == -1) return;
            
            instruction *inst = getInstruction("sw");
            if (!inst) {
                printf("line %d: instruction 'sw' not found\n", linenum);
                return;
            }
            
            printf("line %d: mem[%s] = %s\n", linenum, baseName, varName);
            buildITypeBinary(inst, rs, rt, 0, bin);
            binToHex(bin, hex);
            printf("MIPS: sw r%d, 0(r%d)\n", rt, rs);
            printf("Binary: %s\nHex: %s\n", bin, hex);
            return;
        }

        // Form: var = mem[base]  (load: lw var, 0(base))
        if (sscanf(line, "%31s = mem[%31[^]]]", left, baseName) == 2) {
            int rt = ensureDeclared(left, linenum);
            int rs = ensureDeclared(baseName, linenum);
            if (rt == -1 || rs == -1) return;
            
            instruction *inst = getInstruction("lw");
            if (!inst) {
                printf("line %d: instruction 'lw' not found\n", linenum);
                return;
            }
            
            printf("line %d: %s = mem[%s]\n", linenum, left, baseName);
            buildITypeBinary(inst, rs, rt, 0, bin);
            binToHex(bin, hex);
            printf("MIPS: lw r%d, 0(r%d)\n", rt, rs);
            printf("Binary: %s\nHex: %s\n", bin, hex);
            return;
        }
    }

    // Standard arithmetic a = b + c
    
    if (sscanf(line, "%s = %s %s %s", left, op1, op, op2) == 4) {
        // Check if operands are numeric or variable names
        int op1_is_num = isNumeric(op1);
        int op2_is_num = isNumeric(op2);
        
        int rd = ensureDeclared(left, linenum);
        if (rd == -1) return;
        
        int rs = op1_is_num ? -2 : ensureDeclared(op1, linenum); // -2 indicates immediate
        int rt = op2_is_num ? -2 : ensureDeclared(op2, linenum);
        
        // If either operand is undeclared (and not numeric), skip
        if (!op1_is_num && rs == -1) return;
        if (!op2_is_num && rt == -1) return;

        instruction *inst = NULL;

        if (strcmp(op, "+") == 0) inst = getInstruction("daddu");
        else if (strcmp(op, "-") == 0) inst = getInstruction("dsubu");
        else if (strcmp(op, "*") == 0) inst = getInstruction("dmul");
        else if (strcmp(op, "/") == 0) inst = getInstruction("ddiv");

        if (inst != NULL) {
            printf("line %d: %s = %s %s %s\n", linenum, left, op1, op, op2);
            
            // If either operand is an immediate, handle separately
            if (op1_is_num || op2_is_num) {
                // Extract immediate values
                int imm1 = op1_is_num ? atoi(op1) : 0;
                int imm2 = op2_is_num ? atoi(op2) : 0;
                
                // Get the register for variable operand(s)
                /* variable register chosen below where needed */
                
                int temp = 31; // Use r31 as temporary register
                
                // For addition/subtraction with immediates: use daddiu/dsubiu
                if (strcmp(op, "+") == 0) {
                    instruction *addiu = getInstruction("daddiu");
                    if (addiu) {
                        int imm = op1_is_num ? imm1 : imm2;
                        int var_src = op1_is_num ? rt : rs;
                        
                        printf("Note: Arithmetic with immediate values requires additional handling\n");
                        printf("MIPS: %s r%d, r%d, %d\n", addiu->name, rd, var_src, imm);
                        buildITypeBinary(addiu, var_src, rd, imm, bin);
                        binToHex(bin, hex);
                        printf("Binary: %s\nHex: %s\n", bin, hex);
                    }
                } else if (strcmp(op, "-") == 0) {
                    instruction *dsubu = getInstruction("dsubu");
                    instruction *addiu = getInstruction("daddiu");
                    if (dsubu && addiu) {
                        // For a = b - imm: load imm into temp, then dsubu rd, rs, temp
                        // For a = imm - b: load imm into rd, then dsubu rd, rd, rs
                        printf("Note: Arithmetic with immediate values requires additional handling\n");
                        if (op1_is_num) {
                            // imm - variable case
                            buildITypeBinary(addiu, 0, temp, imm1, bin);
                            binToHex(bin, hex);
                            printf("MIPS: %s r%d, r0, %d\n", addiu->name, temp, imm1);
                            printf("Binary: %s\nHex: %s\n", bin, hex);
                            
                            buildRTypeBinary(dsubu, temp, rt, rd, bin);
                            binToHex(bin, hex);
                            printf("MIPS: %s r%d, r%d, r%d\n", dsubu->name, rd, temp, rt);
                            printf("Binary: %s\nHex: %s\n", bin, hex);
                        } else {
                            // variable - imm case: use daddiu with negative value for subtraction
                            buildITypeBinary(addiu, rs, rd, -imm2, bin);
                            binToHex(bin, hex);
                            printf("MIPS: %s r%d, r%d, %d\n", addiu->name, rd, rs, -imm2);
                            printf("Binary: %s\nHex: %s\n", bin, hex);
                        }
                    }
                } else {
                    printf("Note: Arithmetic with immediate values requires additional handling\n");
                }
            } else {
                // MIPS R-Type instructions are: rd, rs, rt (rd = rs op rt)
                buildRTypeBinary(inst, rs, rt, rd, bin);
                binToHex(bin, hex);

                printf("MIPS: %s r%d, r%d, r%d\n", inst->name, rd, rs, rt);
                printf("Binary: %s\nHex: %s\n", bin, hex);
            }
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