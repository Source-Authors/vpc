// Copyright Valve Corporation, All rights reserved.
//
// This module manages a stack of "script sources".

#ifndef VPC_SCRIPTSOURCE_H_
#define VPC_SCRIPTSOURCE_H_

#define MAX_SYSPRINTMSG 4096
#define MAX_SYSTOKENCHARS 4096

class CScriptSource {
 public:
  CScriptSource() { Set("", NULL, 0, false, NULL); }

  CScriptSource(const char *pScriptName, const char *pScriptData,
                int nScriptLine, bool bFreeScriptAtPop,
                const char *pScriptBase) {
    Set(pScriptName, pScriptData, nScriptLine, bFreeScriptAtPop, pScriptBase);
  }

  void Set(const char *pScriptName, const char *pScriptData, int nScriptLine,
           bool bFreeScriptAtPop, const char *pScriptBase) {
    m_ScriptName = pScriptName;
    m_pScriptData = pScriptData;
    m_nScriptLine = nScriptLine;
    m_bFreeScriptAtPop = bFreeScriptAtPop;
    m_pScriptBase = pScriptBase;
  }

  const char *GetName() const { return m_ScriptName.Get(); }
  const char *GetData() const { return m_pScriptData; }
  // dimhotepus: Start of the buffer, the only pointer that may be freed.
  // GetData() is the read cursor, it moves while the script is parsed.
  const char *GetBase() const { return m_pScriptBase; }
  int GetLine() const { return m_nScriptLine; }
  bool IsFreeScriptAtPop() const { return m_bFreeScriptAtPop; }

 private:
  CUtlString m_ScriptName;
  const char *m_pScriptData;
  const char *m_pScriptBase;
  int m_nScriptLine;
  bool m_bFreeScriptAtPop;
};

class CScript {
 public:
  CScript();

  void PushScript(const char *pFilename);
  void PushScript(const char *pScriptName, const char *ppScriptData,
                  int nScriptLine = 1, bool bFreeScriptAtPop = false);
  void PushCurrentScript();
  void PopScript();
  CScriptSource GetCurrentScript();
  void RestoreScript(const CScriptSource &scriptSource);
  void EnsureScriptStackEmpty();
  void SpewScriptStack();

  const char *GetName() const { return m_ScriptName.Get(); }
  const char *GetData() const { return m_pScriptData; }
  int GetLine() const { return m_nScriptLine; }

  const char *GetToken(bool bAllowLineBreaks);
  const char *PeekNextToken(bool bAllowLineBreaks);
  void SkipRestOfLine();
  void SkipBracedSection();
  void SkipToValidToken();

  bool ParsePropertyValue(const char *pBaseString, char *pOutBuff,
                          intp outBuffSize);

 private:
  const char *SkipWhitespace(const char *data, bool *pHasNewLines,
                             int *pNumLines);
  const char *SkipToValidToken(const char *data, bool *pHasNewLines,
                               int *pNumLines);
  void SkipBracedSection(const char **dataptr, int *numlines);
  void SkipRestOfLine(const char **dataptr, int *numlines);
  const char *PeekNextToken(const char *dataptr, bool bAllowLineBreaks);
  const char *GetToken(const char **dataptr, bool allowLineBreaks,
                       int *pNumLines);

  CUtlStack<CScriptSource> m_ScriptStack;

  int m_nScriptLine;
  int *m_pScriptLine;
  const char *m_pScriptData;
  // dimhotepus: Start of the buffer owned by the current script (the cursor
  // m_pScriptData moves, so it can not be deleted).
  const char *m_pScriptBase;
  CUtlString m_ScriptName;
  bool m_bFreeScriptAtPop;

  char m_Token[MAX_SYSTOKENCHARS];
  char m_PeekToken[MAX_SYSTOKENCHARS];
};

#endif  // VPC_SCRIPTSOURCE_H_
