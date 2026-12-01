// Copyright Valve Corporation, All rights reserved.
//
// Purpose: VPC

#include "vpc.h"

#include "tier0/memdbgon.h"

void CVPC::SetMacro(const char *pName, const char *pValue,
                    bool bSetupDefineInProjectFile) {
  // Setup the macro.
  VPCStatus(false, "Set Macro: $%s = %s", pName, pValue);

  macro_t *pMacro = FindOrCreateMacro(pName, true, pValue);
  pMacro->m_bSetupDefineInProjectFile = bSetupDefineInProjectFile;
  pMacro->m_bInternalCreatedMacro = true;
  pMacro->m_InternalValue = pValue;
}

//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
macro_t *CVPC::FindOrCreateMacro(const char *pName, bool bCreate,
                                 const char *pValue) {
  for (intp i = 0; i < m_Macros.Count(); i++) {
    if (!V_stricmp(pName, m_Macros[i].name.String())) {
      if (pValue && V_stricmp(pValue, m_Macros[i].value.String())) {
        // update
        m_Macros[i].value = pValue;
      }

      return &m_Macros[i];
    }
  }

  if (!bCreate) {
    return NULL;
  }

  intp index = m_Macros.AddToTail();
  m_Macros[index].name = pName;
  m_Macros[index].value = pValue;

  return &m_Macros[index];
}

intp CVPC::GetMacrosMarkedForCompilerDefines(
    CUtlVector<macro_t *> &macroDefines) {
  macroDefines.Purge();

  for (intp i = 0; i < m_Macros.Count(); i++) {
    if (m_Macros[i].m_bSetupDefineInProjectFile) {
      macroDefines.AddToTail(&m_Macros[i]);
    }
  }

  return macroDefines.Count();
}

static int __cdecl SortMacrosByNameLength(const macro_t *lhs,
                                          const macro_t *rhs) {
  if (lhs->name.Length() < rhs->name.Length()) return 1;
  if (lhs->name.Length() > rhs->name.Length()) return -1;
  // dimhotepus: Break ties by name.  qsort is not stable and C libraries order
  // equal elements differently (glibc vs macOS libc), and m_Macros order is
  // the order of the DEFINES vpc writes: generated projects differed between
  // hosts (-D_POSIX=1 -D_LINUX=1 on macOS, -D_LINUX=1 -D_POSIX=1 on Linux).
  // Names are unique (case insensitive, see FindOrCreateMacro), so the order
  // is total and the same everywhere.
  return V_stricmp(lhs->name.String(), rhs->name.String());
}

void CVPC::ResolveMacrosInStringInternal(char const *pString, char *pOutBuff,
                                         int outBuffSize,
                                         bool bStringIsConditional) {
  char macroName[MAX_SYSTOKENCHARS];
  char buffer1[MAX_SYSTOKENCHARS];
  char buffer2[MAX_SYSTOKENCHARS];
  buffer2[0] = '\0';

  // ensure a "greedy" match by sorting longest to shortest
  m_Macros.Sort(SortMacrosByNameLength);

  // iterate and resolve user macros until all macros resolved
  strcpy(buffer1, pString);
  bool bDone;
  do {
    bDone = true;
    bool bDoReplace = true;
    for (intp i = 0; i < m_Macros.Count(); i++) {
      // dimhotepus: sprintf is deprecated (macOS SDK) and unbounded.
      snprintf(macroName, sizeof(macroName), "$%s", m_Macros[i].name.String());
      const char *pFound = V_stristr(buffer1, macroName);
      if (pFound && bStringIsConditional) {
        // if expanding a conditional, give conditionals priority over macros
        // i.e. if the string we've found begins both a macro and conditional,
        // don't expand the macro
        for (intp j = 0; j < m_Conditionals.Count(); j++) {
          if (V_stristr(pFound + 1, m_Conditionals[j].name.String()) ==
              pFound + 1) {
            bDoReplace = false;
            // the warning is super chatty about $LINUX and $POSIX
            if (V_stricmp(macroName, "$LINUX") &&
                V_stricmp(macroName, "$POSIX"))
              g_pVPC->VPCWarning(
                  "Not replacing macro %s with its value (%s) in conditional "
                  "%s\n",
                  macroName,
                  m_Macros[i].value.Length() ? m_Macros[i].value.String()
                                             : "null",
                  pFound);
            break;
          }
        }
      }

      // can't use ispunct as '|' and '&' are punctuation, but we dont want to
      // warn on them
      if (pFound && bStringIsConditional && bDoReplace &&
          (isalnum(pFound[strlen(macroName)]) ||
           pFound[strlen(macroName)] == '_'))
        g_pVPC->VPCWarning(
            "Replacing macro %s with its value (%s) in conditional %s\n",
            macroName,
            m_Macros[i].value.Length() ? m_Macros[i].value.String() : "null",
            pFound);

      if (bDoReplace &&
          Sys_ReplaceString(buffer1, macroName, m_Macros[i].value.String(),
                            buffer2, sizeof(buffer2))) {
        bDone = false;
      }
      strcpy(buffer1, buffer2);
    }
  } while (!bDone);

  intp len = V_strlen(buffer1);
  if (outBuffSize < len) len = outBuffSize;
  memcpy(pOutBuff, buffer1, len);
  pOutBuff[len] = '\0';
}

void CVPC::ResolveMacrosInString(char const *pString, char *pOutBuff,
                                 int outBuffSize) {
  ResolveMacrosInStringInternal(pString, pOutBuff, outBuffSize, false);
}

void CVPC::ResolveMacrosInConditional(char const *pString, char *pOutBuff,
                                      int outBuffSize) {
  ResolveMacrosInStringInternal(pString, pOutBuff, outBuffSize, true);
}

void CVPC::RemoveScriptCreatedMacros() {
  for (intp i = 0; i < m_Macros.Count(); i++) {
    if (!m_Macros[i].m_bInternalCreatedMacro) {
      m_Macros.Remove(i);
      --i;
    } else {
      // dimhotepus: Undo script overrides of VPC's own macros (PLATSUBDIR, ...)
      // so a project parses the same whether it is the first one or not.
      m_Macros[i].value = m_Macros[i].m_InternalValue;
    }
  }
}

const char *CVPC::GetMacroValue(const char *pName) {
  for (intp i = 0; i < m_Macros.Count(); i++) {
    if (!V_stricmp(pName, m_Macros[i].name.String())) {
      return m_Macros[i].value.String();
    }
  }

  // not found
  return "";
}
