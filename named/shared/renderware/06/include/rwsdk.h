#ifndef RWSDK_H
#define RWSDK_H

/* RenderWare's public types and functions, as the debug info of the tennis game that uses the library records them. */

typedef int long128 __attribute__((mode(TI)));
typedef unsigned int u_long128 __attribute__((mode(TI)));
enum RpAnimType {
    rpERR = 0,
    rpTRANSLATE = 1,
    rpROTATE = 2,
    rpANIMTYPEFORCEENUMSIZEINT = 2147483647
};
enum RpAtomicFlag {
    rpATOMICCOLLISIONTEST = 1,
    rpATOMICRENDER = 4,
    rpATOMICFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpAtomicPrivateFlag {
    rpATOMICPRIVATEWORLDBOUNDDIRTY = 1,
    rpATOMICPRIVATEFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpAtomicSetGeomFlag {
    rpATOMICSAMEBOUNDINGSPHERE = 1,
    rpATOMICSETGEOMFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpGeometryFlag {
    rpGEOMETRYTRISTRIP = 1,
    rpGEOMETRYTEXTURED = 4,
    rpGEOMETRYPRELIT = 8,
    rpGEOMETRYNORMALS = 16,
    rpGEOMETRYLIGHT = 32,
    rpGEOMETRYMODULATEMATERIALCOLOR = 64,
    rpGEOMETRYFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpGeometryLockMode {
    rpGEOMETRYLOCKPOLYGONS = 1,
    rpGEOMETRYLOCKVERTICES = 2,
    rpGEOMETRYLOCKNORMALS = 4,
    rpGEOMETRYLOCKTEXCOORDS = 8,
    rpGEOMETRYLOCKPRELIGHT = 32,
    rpGEOMETRYLOCKALL = 63,
    rpGEOMETRYLOCKMODEFORCEENUMSIZEINT = 2147483647
};
enum RpInterpolatorFlag {
    rpINTERPOLATORDIRTYINSTANCE = 1,
    rpINTERPOLATORDIRTYSPHERE = 2,
    rpINTERPOLATORFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpLightFlag {
    rpLIGHTLIGHTATOMICS = 1,
    rpLIGHTLIGHTWORLD = 2,
    rpLIGHTFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpLightType {
    rpNALIGHTTYPE = 0,
    rpLIGHTDIRECTIONAL = 1,
    rpLIGHTAMBIENT = 2,
    rpLIGHTPOINT = 128,
    rpLIGHTSPOT = 129,
    rpLIGHTSPOTSOFT = 130,
    rpLIGHTTYPEFORCEENUMSIZEINT = 2147483647
};
enum RpMeshHeaderFlags {
    rpMESHHEADERTRISTRIP = 1,
    rpMESHHEADERTRIFAN = 2,
    rpMESHHEADERLINELIST = 4,
    rpMESHHEADERPOLYLINE = 8,
    rpMESHHEADERPOINTLIST = 16,
    rpMESHHEADERPRIMMASK = 255,
    rpMESHHEADERUNINDEXED = 256,
    rpMESHHEADERFLAGSFORCEENUMSIZEINT = 2147483647
};
enum RpSkyRenderState {
    rpSKYRENDERSTATENARENDERSTATE = 0,
    rpSKYRENDERSTATEDITHER = 1,
    rpSKYRENDERSTATEALPHA_1 = 2,
    rpSKYRENDERSTATEATEST_1 = 3,
    rpSKYRENDERSTATEFARFOGPLANE = 4,
    rpSKYRENDERSTATEFORCEENUMSIZEINT = 2147483647
};
enum RpWorldFlag {
    rpWORLDTRISTRIP = 1,
    rpWORLDTEXTURED = 4,
    rpWORLDPRELIT = 8,
    rpWORLDNORMALS = 16,
    rpWORLDLIGHT = 32,
    rpWORLDMODULATEMATERIALCOLOR = 64,
    rpWORLDSECTORSOVERLAP = 1073741824,
    rpWORLDFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpWorldPrivateFlag {
    rpWORLDSINGLEMALLOC = 1,
    rpWORLDPRIVATEFLAGFORCEENUMSIZEINT = 2147483647
};
enum RpWorldRenderOrder {
    rpWORLDRENDERNARENDERORDER = 0,
    rpWORLDRENDERFRONT2BACK = 1,
    rpWORLDRENDERBACK2FRONT = 2,
    rpWORLDRENDERORDERFORCEENUMSIZEINT = 2147483647
};
enum RwBlendFunction {
    rwBLENDNABLEND = 0,
    rwBLENDZERO = 1,
    rwBLENDONE = 2,
    rwBLENDSRCCOLOR = 3,
    rwBLENDINVSRCCOLOR = 4,
    rwBLENDSRCALPHA = 5,
    rwBLENDINVSRCALPHA = 6,
    rwBLENDDESTALPHA = 7,
    rwBLENDINVDESTALPHA = 8,
    rwBLENDDESTCOLOR = 9,
    rwBLENDINVDESTCOLOR = 10,
    rwBLENDSRCALPHASAT = 11,
    rwBLENDFUNCTIONFORCEENUMSIZEINT = 2147483647
};
enum RwCameraClearMode {
    rwCAMERACLEARIMAGE = 1,
    rwCAMERACLEARZ = 2,
    rwCAMERACLEARSTENCIL = 4,
    rwCAMERACLEARMODEFORCEENUMSIZEINT = 2147483647
};
enum RwCameraProjection {
    rwNACAMERAPROJECTION = 0,
    rwPERSPECTIVE = 1,
    rwPARALLEL = 2,
    rwCAMERAPROJECTIONFORCEENUMSIZEINT = 2147483647
};
enum RwClipFlag {
    rwXLOCLIP = 1,
    rwXHICLIP = 2,
    rwXCLIP = 3,
    rwYLOCLIP = 4,
    rwYHICLIP = 8,
    rwYCLIP = 12,
    rwZLOCLIP = 16,
    rwZHICLIP = 32,
    rwZCLIP = 48,
    rwCLIPMASK = 63,
    rwCLIPFLAGFORCEENUMSIZEINT = 2147483647
};
enum RwCoreDeviceSystemFn {
    rwDEVICESYSTEMOPEN = 0,
    rwDEVICESYSTEMCLOSE = 1,
    rwDEVICESYSTEMSTART = 2,
    rwDEVICESYSTEMSTOP = 3,
    rwDEVICESYSTEMREGISTER = 4,
    rwDEVICESYSTEMGETNUMMODES = 5,
    rwDEVICESYSTEMGETMODEINFO = 6,
    rwDEVICESYSTEMUSEMODE = 7,
    rwDEVICESYSTEMFOCUS = 8,
    rwDEVICESYSTEMINITPIPELINE = 9,
    rwDEVICESYSTEMGETMODE = 10,
    rwDEVICESYSTEMSTANDARDS = 11,
    rwDEVICESYSTEMGETTEXMEMSIZE = 12,
    rwDEVICESYSTEMGETNUMSUBSYSTEMS = 13,
    rwDEVICESYSTEMGETSUBSYSTEMINFO = 14,
    rwDEVICESYSTEMGETCURRENTSUBSYSTEM = 15,
    rwDEVICESYSTEMSETSUBSYSTEM = 16,
    rwDEVICESYSTEMFINALIZESTART = 17,
    rwDEVICESYSTEMINITIATESTOP = 18,
    rwDEVICESYSTEMGETMAXTEXTURESIZE = 19,
    rwDEVICESYSTEMRXPIPELINEREQUESTPIPE = 20,
    rwDEVICESYSTEMGETMETRICBLOCK = 21,
    rwDEVICESYSTEMDD = 4096,
    rwCOREDEVICESYSTEMFNFORCEENUMSIZEINT = 2147483647
};
enum RwCorePluginID {
    rwID_NAOBJECT = 0,
    rwID_STRUCT = 1,
    rwID_STRING = 2,
    rwID_EXTENSION = 3,
    rwID_CAMERA = 5,
    rwID_TEXTURE = 6,
    rwID_MATERIAL = 7,
    rwID_MATLIST = 8,
    rwID_ATOMICSECT = 9,
    rwID_PLANESECT = 10,
    rwID_WORLD = 11,
    rwID_SPLINE = 12,
    rwID_MATRIX = 13,
    rwID_FRAMELIST = 14,
    rwID_GEOMETRY = 15,
    rwID_CLUMP = 16,
    rwID_LIGHT = 18,
    rwID_UNICODESTRING = 19,
    rwID_ATOMIC = 20,
    rwID_TEXTURENATIVE = 21,
    rwID_TEXDICTIONARY = 22,
    rwID_ANIMDATABASE = 23,
    rwID_IMAGE = 24,
    rwID_SKINANIMATION = 25,
    rwID_GEOMETRYLIST = 26,
    rwCOREPLUGINIDFORCEENUMSIZEINT = 2147483647
};
enum RwCriterionPluginID {
    rwID_COREPLUGIN = 1,
    rwID_WORLDPLUGIN = 2,
    rwID_TOOLPLUGIN = 3,
    rwID_TOOL2PLUGIN = 4,
    rwCRITERIONPLUGINIDFORCEENUMSIZEINT = 2147483647
};
enum RwDebugType {
    rwNADEBUGTYPE = 0,
    rwDEBUGASSERT = 1,
    rwDEBUGERROR = 2,
    rwDEBUGMESSAGE = 3,
    rwDEBUGTRACE = 4,
    rwDEBUGTYPEFORCEENUMSIZEINT = 2147483647
};
enum RwEngineInitFlag {
    rwENGINEINITFREELISTS = 0,
    rwENGINEINITNOFREELISTS = 1,
    rwENGINEINITFLAGFORCEENUMSIZEINT = 2147483647
};
enum RwEngineStatus {
    rwENGINESTATUSIDLE = 0,
    rwENGINESTATUSINITED = 1,
    rwENGINESTATUSOPENED = 2,
    rwENGINESTATUSSTARTED = 3,
    rwENGINESTATUSFORCEENUMSIZEINT = 2147483647
};
enum RwErrorCodeCommon {
    E_RW_NOERROR = -2147483648,
    E_RW_BADENGINESTATE = -2147483647,
    E_RW_BADOPEN = -2147483646,
    E_RW_BADPARAM = -2147483645,
    E_RW_BADVERSION = -2147483644,
    E_RW_DEBUGSTACK = -2147483643,
    E_RW_DEFAULTPIPELINECREATION = -2147483642,
    E_RW_FRAMENOMATRIX = -2147483641,
    E_RW_INVIMAGEDEPTH = -2147483640,
    E_RW_INVIMAGEFORMAT = -2147483639,
    E_RW_INVIMAGEMASK = -2147483638,
    E_RW_INVIMAGESIZE = -2147483637,
    E_RW_INVRASTERDEPTH = -2147483636,
    E_RW_INVRASTERFORMAT = -2147483635,
    E_RW_INVRASTERLOCKREQ = -2147483634,
    E_RW_INVRASTERMIPLEVEL = -2147483633,
    E_RW_INVRASTERSIZE = -2147483632,
    E_RW_INVRASTERUNLOCKREQ = -2147483631,
    E_RW_NOFRAME = -2147483630,
    E_RW_NOMEM = -2147483629,
    E_RW_NOMIPMAPGENERATIONCALLBACK = -2147483628,
    E_RW_NOTSSEENABLEDCPU = -2147483627,
    E_RW_NULLP = -2147483626,
    E_RW_PLUGININIT = -2147483625,
    E_RW_PLUGINNOTINIT = -2147483624,
    E_RW_RANGE = -2147483623,
    E_RW_READ = -2147483622,
    E_RW_REDUNDANT_FUNCTION = -2147483621,
    E_RW_WRITE = -2147483620,
    E_RX_MESHES_RANGES_OVERLAP = -2147483619,
    E_RW_STRING_TRUNCATION = -2147483618,
    E_RW_LASTERROR = 2147483647
};
enum RwErrorCodePlugin_errcore {
    E_RW_BADWINDOW = 0,
    E_RW_CHUNKTYPEGET = 1,
    E_RW_DEVICEERROR = 2,
    E_RW_DEVICEOPEN = 3,
    E_RW_DEVICESTART = 4,
    E_RW_ENDOFSTREAM = 5,
    E_RW_FRAMEDESTROYSTATIC = 6,
    E_RW_FRAMEBUFFERMISMATCH = 7,
    E_RW_FREELISTFREED = 8,
    E_RW_FREELISTINVADDRESS = 9,
    E_RW_FREELISTINVMEMBOUND = 10,
    E_RW_FREELISTTRASH = 11,
    E_RW_INSUFFICIENTRESOURCES = 12,
    E_RW_INVSTREAMACCESSTYPE = 13,
    E_RW_INVSTREAMTYPE = 14,
    E_RW_NEGCLIPPLANE = 15,
    E_RW_NOCAMERA = 16,
    E_RW_NOFRAMEBUFFER = 17,
    E_RW_NOPARENT = 18,
    E_RW_RASTERRECT = 19,
    E_RW_RASTERSTACK = 20,
    E_RW_RASTERSTACKEMPTY = 21,
    E_RW_READTEXMASK = 22,
    E_RW_STREAMOPEN = 23,
    E_RW_SYSTEMREQUEST = 24,
    E_RW_ZEROLENGTH = 25,
    E_RX_CANNOT_TRANSFER_BETWEEN_NODES = 26,
    E_RX_CANNOT_TRANSFER_FROM_NODE_TO_PIPELINE = 27,
    E_RX_CYCLICPIPELINE = 28,
    E_RX_DEP_DEPENDENCIESMISMATCH = 29,
    E_RX_DEP_DUPLICATECLUSTERDEFS = 30,
    E_RX_DEP_NULLCLUSTERDEF = 31,
    E_RX_DEP_OUTOFMEMORY = 32,
    E_RX_EMPTYPIPELINE = 33,
    E_RX_FRAGMENTEDPIPELINE = 34,
    E_RX_IM3DNOTACTIVE = 35,
    E_RX_INVALIDENTRYPOINT = 36,
    E_RX_INVALIDPRIMTYPE = 37,
    E_RX_INVALIDRESUMEPIPELINE = 38,
    E_RX_LOCKEDPIPE = 39,
    E_RX_NODETOOMANYCLUSTERSOFINTEREST = 40,
    E_RX_NODETOOMANYOUTPUTS = 41,
    E_RX_NODE_EXECUTION_FAILED = 42,
    E_RX_NOVERTS = 43,
    E_RX_PACKETPTRINVALID = 44,
    E_RX_PACKETSCOPYFAILED = 45,
    E_RX_RUNFROMNOTVALID = 46,
    E_RX_RUNTOANDRUNFROM = 47,
    E_RX_RUNTONOTVALID = 48,
    E_RX_TOOMANYVERTS = 49,
    E_RX_UNFINISHEDPIPELINE = 50,
    E_RX_UNLOCKEDPIPE = 51,
    E_RX_UNPROCESSED_PACKETS = 52,
    E_RX_UNSATISFIED_REQUIREMENTS = 53,
    rwLASTERROR_errcore = 2147483647
};
enum RwFogType {
    rwFOGTYPENAFOGTYPE = 0,
    rwFOGTYPELINEAR = 1,
    rwFOGTYPEEXPONENTIAL = 2,
    rwFOGTYPEEXPONENTIAL2 = 3,
    rwFOGTYPEFORCEENUMSIZEINT = 2147483647
};
enum RwFrustumTestResult {
    rwSPHEREOUTSIDE = 0,
    rwSPHEREBOUNDARY = 1,
    rwSPHEREINSIDE = 2,
    rwFRUSTUMTESTRESULTFORCEENUMSIZEINT = 2147483647
};
enum RwIm3DTransformFlags {
    rwIM3D_VERTEXUV = 1,
    rwIM3D_ALLOPAQUE = 2,
    rwIM3D_NOCLIP = 4,
    rwIM3D_VERTEXXYZ = 8,
    rwIM3D_VERTEXRGBA = 16,
    rwIM3DTRANSFORMFLAGSFORCEENUMSIZEINT = 2147483647
};
enum RwImageFlag {
    rwNAIMAGEFLAG = 0,
    rwIMAGEALLOCATED = 1,
    rwIMAGEGAMMACORRECTED = 2,
    rwIMAGEFLAGFORCEENUMSIZEINT = 2147483647
};
enum RwMatrixFlag {
    rwMATRIXINTERNALIDENTITY = 131072,
    rwMATRIXFLAGFORCEENUMSIZEINT = 2147483647
};
enum RwMatrixOptimizations {
    rwMATRIXOPTIMIZE_IDENTITY = 131072,
    rwMATRIXOPTIMIZATIONSFORCEENUMSIZEINT = 2147483647
};
enum RwMatrixType {
    rwMATRIXTYPENORMAL = 1,
    rwMATRIXTYPEORTHOGANAL = 2,
    rwMATRIXTYPEORTHONORMAL = 3,
    rwMATRIXTYPEMASK = 3,
    rwMATRIXTYPEFORCEENUMSIZEINT = 2147483647
};
enum RwOpCombineType {
    rwCOMBINEREPLACE = 0,
    rwCOMBINEPRECONCAT = 1,
    rwCOMBINEPOSTCONCAT = 2,
    rwOPCOMBINETYPEFORCEENUMSIZEINT = 2147483647
};
enum RwPlaneType {
    rwXPLANE = 0,
    rwYPLANE = 4,
    rwZPLANE = 8,
    rwPLANETYPEFORCEENUMSIZEINT = 2147483647
};
enum RwPlatformID {
    rwID_PCDX7 = 1,
    rwID_PCOGL = 2,
    rwID_MAC = 3,
    rwID_PS2 = 4,
    rwID_XBOX = 5,
    rwID_GAMECUBE = 6,
    rwPLATFROMIDFORCEENUMSIZEINT = 2147483647
};
enum RwPluginVendor {
    rwVENDORID_CORE = 0,
    rwVENDORID_CRITERIONTK = 1,
    rwVENDORID_REDLINERACER = 2,
    rwVENDORID_CSLRD = 3,
    rwVENDORID_CRITERIONINT = 4,
    rwVENDORID_CRITERIONWORLD = 5,
    rwVENDORID_BETA = 6,
    rwVENDORID_CRITERIONRM = 7,
    rwPLUGINVENDORFORCEENUMSIZEINT = 2147483647
};
enum RwPrimitiveType {
    rwPRIMTYPENAPRIMTYPE = 0,
    rwPRIMTYPELINELIST = 1,
    rwPRIMTYPEPOLYLINE = 2,
    rwPRIMTYPETRILIST = 3,
    rwPRIMTYPETRISTRIP = 4,
    rwPRIMTYPETRIFAN = 5,
    rwPRIMTYPEPOINTLIST = 6,
    rwPRIMITIVETYPEFORCEENUMSIZEINT = 2147483647
};
enum RwRasterFlipMode {
    rwRASTERFLIPDONTWAIT = 0,
    rwRASTERFLIPWAITVSYNC = 1,
    rwRASTERFLIPMODEFORCEENUMSIZEINT = 2147483647
};
enum RwRasterFormat {
    rwRASTERFORMATDEFAULT = 0,
    rwRASTERFORMAT1555 = 256,
    rwRASTERFORMAT565 = 512,
    rwRASTERFORMAT4444 = 768,
    rwRASTERFORMATLUM8 = 1024,
    rwRASTERFORMAT8888 = 1280,
    rwRASTERFORMAT888 = 1536,
    rwRASTERFORMAT16 = 1792,
    rwRASTERFORMAT24 = 2048,
    rwRASTERFORMAT32 = 2304,
    rwRASTERFORMAT555 = 2560,
    rwRASTERFORMATAUTOMIPMAP = 4096,
    rwRASTERFORMATPAL8 = 8192,
    rwRASTERFORMATPAL4 = 16384,
    rwRASTERFORMATMIPMAP = 32768,
    rwRASTERFORMATPIXELFORMATMASK = 3840,
    rwRASTERFORMATMASK = 65280,
    rwRASTERFORMATFORCEENUMSIZEINT = 2147483647
};
enum RwRasterLockMode {
    rwRASTERLOCKWRITE = 1,
    rwRASTERLOCKREAD = 2,
    rwRASTERLOCKNOFETCH = 4,
    rwRASTERLOCKMODEFORCEENUMSIZEINT = 2147483647
};
enum RwRasterPrivateFlag {
    rwRASTERGAMMACORRECTED = 1,
    rwRASTERPIXELLOCKEDREAD = 2,
    rwRASTERPIXELLOCKEDWRITE = 4,
    rwRASTERPALETTELOCKEDREAD = 8,
    rwRASTERPALETTELOCKEDWRITE = 16,
    rwRASTERPRIVATEFLAGFORCEENUMSIZEINT = 2147483647
};
enum RwRasterType {
    rwRASTERTYPENORMAL = 0,
    rwRASTERTYPEZBUFFER = 1,
    rwRASTERTYPECAMERA = 2,
    rwRASTERTYPETEXTURE = 4,
    rwRASTERTYPECAMERATEXTURE = 5,
    rwRASTERTYPEMASK = 7,
    rwRASTERDONTALLOCATE = 128,
    rwRASTERTYPEFORCEENUMSIZEINT = 2147483647
};
enum RwRenderState {
    rwRENDERSTATENARENDERSTATE = 0,
    rwRENDERSTATETEXTURERASTER = 1,
    rwRENDERSTATETEXTUREADDRESS = 2,
    rwRENDERSTATETEXTUREADDRESSU = 3,
    rwRENDERSTATETEXTUREADDRESSV = 4,
    rwRENDERSTATETEXTUREPERSPECTIVE = 5,
    rwRENDERSTATEZTESTENABLE = 6,
    rwRENDERSTATESHADEMODE = 7,
    rwRENDERSTATEZWRITEENABLE = 8,
    rwRENDERSTATETEXTUREFILTER = 9,
    rwRENDERSTATESRCBLEND = 10,
    rwRENDERSTATEDESTBLEND = 11,
    rwRENDERSTATEVERTEXALPHAENABLE = 12,
    rwRENDERSTATEBORDERCOLOR = 13,
    rwRENDERSTATEFOGENABLE = 14,
    rwRENDERSTATEFOGCOLOR = 15,
    rwRENDERSTATEFOGTYPE = 16,
    rwRENDERSTATEFOGDENSITY = 17,
    rwRENDERSTATEFOGTABLE = 18,
    rwRENDERSTATEALPHAPRIMITIVEBUFFER = 19,
    rwRENDERSTATESTENCILENABLE = 20,
    rwRENDERSTATESTENCILOPERATIONFAIL = 21,
    rwRENDERSTATESTENCILOPERATIONZFAIL = 22,
    rwRENDERSTATESTENCILOPERATIONZPASS = 23,
    rwRENDERSTATESTENCILFUNCTION = 24,
    rwRENDERSTATESTENCILFUNCTIONREFERENCE = 25,
    rwRENDERSTATESTENCILFUNCTIONMASK = 26,
    rwRENDERSTATEFORCEENUMSIZEINT = 2147483647
};
enum RwShadeMode {
    rwSHADEMODENASHADEMODE = 0,
    rwSHADEMODEFLAT = 1,
    rwSHADEMODEGOURAUD = 2,
    rwSHADEMODEFORCEENUMSIZEINT = 2147483647
};
enum RwStencilFunction {
    rwSTENCILFUNCTIONNASTENCILFUNCTION = 0,
    rwSTENCILFUNCTIONNEVER = 1,
    rwSTENCILFUNCTIONALWAYS = 2,
    rwSTENCILFUNCTIONLESS = 3,
    rwSTENCILFUNCTIONLESSEQUAL = 4,
    rwSTENCILFUNCTIONEQUAL = 5,
    rwSTENCILFUNCTIONNOTEQUAL = 6,
    rwSTENCILFUNCTIONGREATEREQUAL = 7,
    rwSTENCILFUNCTIONGREATER = 8,
    rwSTENCILFUNCTIONFORCEENUMSIZEINT = 2147483647
};
enum RwStencilOperation {
    rwSTENCILOPERATIONNASTENCILOPERATION = 0,
    rwSTENCILOPERATIONKEEP = 1,
    rwSTENCILOPERATIONZERO = 2,
    rwSTENCILOPERATIONREPLACE = 3,
    rwSTENCILOPERATIONINCR = 4,
    rwSTENCILOPERATIONDECR = 5,
    rwSTENCILOPERATIONINVERT = 6,
    rwSTENCILOPERATIONFORCEENUMSIZEINT = 2147483647
};
enum RwStreamAccessType {
    rwNASTREAMACCESS = 0,
    rwSTREAMREAD = 1,
    rwSTREAMWRITE = 2,
    rwSTREAMAPPEND = 3,
    rwSTREAMACCESSTYPEFORCEENUMSIZEINT = 2147483647
};
enum RwStreamType {
    rwNASTREAM = 0,
    rwSTREAMFILE = 1,
    rwSTREAMFILENAME = 2,
    rwSTREAMMEMORY = 3,
    rwSTREAMCUSTOM = 4,
    rwSTREAMTYPEFORCEENUMSIZEINT = 2147483647
};
enum RwTextureAddressMode {
    rwTEXTUREADDRESSNATEXTUREADDRESS = 0,
    rwTEXTUREADDRESSWRAP = 1,
    rwTEXTUREADDRESSMIRROR = 2,
    rwTEXTUREADDRESSCLAMP = 3,
    rwTEXTUREADDRESSBORDER = 4,
    rwTEXTUREADDRESSMODEFORCEENUMSIZEINT = 2147483647
};
enum RwTextureFilterMode {
    rwFILTERNAFILTERMODE = 0,
    rwFILTERNEAREST = 1,
    rwFILTERLINEAR = 2,
    rwFILTERMIPNEAREST = 3,
    rwFILTERMIPLINEAR = 4,
    rwFILTERLINEARMIPNEAREST = 5,
    rwFILTERLINEARMIPLINEAR = 6,
    rwTEXTUREFILTERMODEFORCEENUMSIZEINT = 2147483647
};
enum RwTextureStreamFlags {
    rwNATEXTURESTREAMFLAG = 0,
    rwTEXTURESTREAMFLAGSUSERMIPMAPS = 1,
    rwTEXTURESTREAMFLAGSFORCEENUMSIZEINT = 2147483647
};
enum RwVideoModeFlag {
    rwVIDEOMODEEXCLUSIVE = 1,
    rwVIDEOMODEINTERLACE = 2,
    rwVIDEOMODEFFINTERLACE = 4,
    rwVIDEOMODEFSAA0 = 8,
    rwVIDEOMODEFSAA1 = 16,
    rwVIDEOMODEforceEnumSize = 2147483647,
    rwVIDEOMODEFLAGFORCEENUMSIZEINT = 2147483647
};
enum RxClusterForcePresent {
    rxCLALLOWABSENT = 0,
    rxCLFORCEPRESENT = 1,
    rxCLUSTERFORCEPRESENTFORCEENUMSIZEINT = 2147483647
};
enum RxClusterValid {
    rxCLVALID_NOCHANGE = 0,
    rxCLVALID_VALID = 1,
    rxCLVALID_INVALID = 2,
    rxCLUSTERVALIDFORCEENUMSIZEINT = 2147483647
};
enum RxClusterValidityReq {
    rxCLREQ_DONTWANT = 0,
    rxCLREQ_REQUIRED = 1,
    rxCLREQ_OPTIONAL = 2,
    rxCLUSTERVALIDITYREQFORCEENUMSIZEINT = 2147483647
};
enum RxGeometryFlag {
    rxGEOMETRY_TRISTRIP = 1,
    rxGEOMETRY_COLORED = 2,
    rxGEOMETRY_TEXTURED = 4,
    rxGEOMETRY_PRELIT = 8,
    rxGEOMETRY_NORMALS = 16,
    rxGEOMETRY_LIGHT = 32,
    rxGEOMETRY_MODULATE = 64,
    rxGEOMETRYFLAGFORCEENUMSIZEINT = 2147483647
};
enum RxNodeDefEditable {
    rxNODEDEFCONST = 0,
    rxNODEDEFEDITABLE = 1,
    rxNODEDEFEDITABLEFORCEENUMSIZEINT = 2147483647
};
enum RxPS2ClusterAttrib {
    CL_ATTRIB_REQUIRED = 1,
    CL_ATTRIB_READ = 2,
    CL_ATTRIB_WRITE = 4,
    CL_ATTRIB_READWRITE = 6,
    CL_ATTRIB_DONT_FILL = 8,
    CL_ATTRIB_PLACEHOLDER = 16,
    CL_ATTRIB_OPAQUE = 8192,
    CL_ATTRIB_STATIC = 32768,
    rxRXPS2CLUSTERATTRIBSFORCEENUMSIZEINT = 2147483647
};
enum RxPS2ClusterFormatAttrib {
    CL_S32 = 1610612736,
    CL_V2_32 = 1677721600,
    CL_V2_16 = 1694498816,
    CL_V3_32 = 1744830464,
    CL_V4_32 = 1811939328,
    CL_V4_16 = 1828716544,
    CL_V4_8 = 1845493760,
    CL_USN = 16384,
    CL_TYPE_MASK = 4278206464,
    rxRXPS2CLUSTERFORMATATTRIBSFORCEENUMSIZEINT = 2147483647
};
enum RxPS2ClusterType {
    CL_XYZ = 0,
    CL_UV = 1,
    CL_RGBA = 2,
    CL_NORMAL = 3,
    CL_USER1 = 4,
    CL_USER2 = 5,
    CL_USER3 = 6,
    CL_USER4 = 7,
    CL_MAXCL = 8,
    rxPS2CLUSTERTYPFORCEENUMSIZEINT = 2147483647
};
enum RxPS2ObjectType {
    rxOBJTYPE_WORLDSECTOR = 0,
    rxOBJTYPE_ATOMIC = 1,
    rxOBJTYPE_IM3D = 2,
    rxOBJTYPEFORCEENUMSIZEINT = 2147483647
};
enum RxRenderStateFlag {
    rxRENDERSTATEFLAG_TEXTUREPERSPECTIVE = 1,
    rxRENDERSTATEFLAG_ZTESTENABLE = 2,
    rxRENDERSTATEFLAG_ZWRITEENABLE = 4,
    rxRENDERSTATEFLAG_VERTEXALPHAENABLE = 8,
    rxRENDERSTATEFLAG_FOGENABLE = 16,
    rxRENDERSTATEFLAG_ALPHAPRIMITIVEBUFFER = 32,
    rxRENDERSTATEFLAGFORCEENUMSIZEINT = 2147483647
};
enum _rpGeometryInstanceFlags {
    rpGEOMETRYPERSISTENT = 1,
    rpGEOMETRYINSTANCE = 2,
    rpGEOMETRYINSTANCEFLAGSFORCEENUMSIZEINT = 2147483647
};
enum rpLightPrivateFlag {
    rpLIGHTPRIVATENOCHROMA = 1,
    rpLIGHTPRIVATEFLAGFORCEENUMSIZEINT = 2147483647
};
enum rpStateFlags {
    rpDIRTY = 1,
    rpNEWINTERP = 2,
    rpSTATEFLAGSFORCEENUMSIZEINT = 2147483647
};
enum rwFramePrivateFlags {
    rwFRAMEPRIVATEHIERARCHYSYNCLTM = 1,
    rwFRAMEPRIVATEHIERARCHYSYNCOBJ = 2,
    rwFRAMEPRIVATESUBTREESYNCLTM = 4,
    rwFRAMEPRIVATESUBTREESYNCOBJ = 8,
    rwFRAMEPRIVATESTATIC = 16,
    rwFRAMEPRIVATEFLAGSFORCEENUMSIZEINT = 2147483647
};
enum rwResEntryMemoryPool {
    rwMEMORYPOOLDEFAULT = 0,
    rwMEMORYPOOLARENA = 1,
    rwMEMORYFORCEENUMSIZEINT = 2147483647
};
enum rxEmbeddedPacketState {
    rxPKST_PACKETLESS = 0,
    rxPKST_UNUSED = 1,
    rxPKST_INUSE = 2,
    rxPKST_PENDING = 3,
    rxEMBEDDEDPACKETSTATEFORCEENUMSIZEINT = 2147483647
};
typedef unsigned int size_t;
typedef struct {
    unsigned int FBP : 9;                           // 0x0
    unsigned int FBW : 6;                           // 0x1
    unsigned int PSM : 5;                           // 0x1
    unsigned int p0 : 12;                           // 0x2
    unsigned int DBX : 11;                          // 0x4
    unsigned int DBY : 11;                          // 0x5
    unsigned int p1 : 10;                           // 0x6
} tGS_DISPFB1;    // 0x8 bytes
typedef struct {
    unsigned int DX : 12;                           // 0x0
    unsigned int DY : 11;                           // 0x1
    unsigned int MAGH : 4;                          // 0x2
    unsigned int MAGV : 2;                          // 0x3
    unsigned int p0 : 3;                            // 0x3
    unsigned int DW : 12;                           // 0x4
    unsigned int DH : 11;                           // 0x5
    unsigned int p1 : 9;                            // 0x6
} tGS_DISPLAY1;    // 0x8 bytes
typedef int RwFixed;
typedef int RwInt32;
typedef unsigned int RwUInt32;
typedef short RwInt16;
typedef unsigned short RwUInt16;
typedef unsigned char RwUInt8;
typedef signed char RwInt8;
typedef char RwChar;
typedef float RwReal;
typedef RwInt32 RwBool;
typedef long long RwInt64;
typedef unsigned long long RwUInt64;
typedef long128 RwInt128;
typedef u_long128 RwUInt128;
typedef union RwSplitBits RwSplitBits;
union RwSplitBits {
    RwReal nReal;
    RwInt32 nInt;
    RwUInt32 nUInt;
};    // 0x4 bytes
typedef struct RwSplitFixed RwSplitFixed;
struct RwSplitFixed {
    RwUInt16 fractional;                            // 0x0
    RwInt16 integral;                               // 0x2
};    // 0x4 bytes
typedef union RwUnionReal RwUnionReal;
union RwUnionReal {
    RwReal real;
    float floating;
    RwFixed fixed;
    RwSplitFixed splitfixed;
};    // 0x4 bytes
typedef struct RwV2d RwV2d;
struct RwV2d {
    RwReal x;                                       // 0x0
    RwReal y;                                       // 0x4
};    // 0x8 bytes
typedef struct RwV3d RwV3d;
struct RwV3d {
    RwReal x;                                       // 0x0
    RwReal y;                                       // 0x4
    RwReal z;                                       // 0x8
};    // 0xC bytes
typedef struct RwRect RwRect;
struct RwRect {
    RwInt32 x;                                      // 0x0
    RwInt32 y;                                      // 0x4
    RwInt32 w;                                      // 0x8
    RwInt32 h;                                      // 0xC
};    // 0x10 bytes
typedef struct RwSphere RwSphere;
struct RwSphere {
    RwV3d center;                                   // 0x0
    RwReal radius;                                  // 0xC
};    // 0x10 bytes
typedef struct RwLine RwLine;
struct RwLine {
    RwV3d start;                                    // 0x0
    RwV3d end;                                      // 0xC
};    // 0x18 bytes
typedef struct RwTexCoords RwTexCoords;
struct RwTexCoords {
    RwReal u;                                       // 0x0
    RwReal v;                                       // 0x4
};    // 0x8 bytes
typedef struct RwSLLink RwSLLink;
struct RwSLLink {
    RwSLLink *next;                                 // 0x0
};    // 0x4 bytes
typedef struct RwSingleList RwSingleList;
struct RwSingleList {
    RwSLLink link;                                  // 0x0
};    // 0x4 bytes
typedef struct RwLLLink RwLLLink;
struct RwLLLink {
    RwLLLink *next;                                 // 0x0
    RwLLLink *prev;                                 // 0x4
};    // 0x8 bytes
typedef struct RwLinkList RwLinkList;
struct RwLinkList {
    RwLLLink link;                                  // 0x0
};    // 0x8 bytes
typedef struct RwSurfaceProperties RwSurfaceProperties;
struct RwSurfaceProperties {
    RwReal ambient;                                 // 0x0
    RwReal specular;                                // 0x4
    RwReal diffuse;                                 // 0x8
};    // 0xC bytes
typedef struct RwPlane RwPlane;
struct RwPlane {
    RwV3d normal;                                   // 0x0
    RwReal distance;                                // 0xC
};    // 0x10 bytes
typedef enum RwPlaneType RwPlaneType;
typedef enum RwPluginVendor RwPluginVendor;
typedef enum RwCorePluginID RwCorePluginID;
typedef enum RwCriterionPluginID RwCriterionPluginID;
typedef enum RwPlatformID RwPlatformID;
typedef struct RwObject RwObject;
struct RwObject {
    RwUInt8 type;                                   // 0x0
    RwUInt8 subType;                                // 0x1
    RwUInt8 flags;                                  // 0x2
    RwUInt8 privateFlags;                           // 0x3
    void *parent;                                   // 0x4
};    // 0x8 bytes
typedef RwObject *(*RwObjectCallBack)();
typedef struct rxHeapFreeBlock rxHeapFreeBlock;
typedef struct rxHeapBlockHeader rxHeapBlockHeader;
struct rxHeapFreeBlock {
    RwUInt32 size;                                  // 0x0
    rxHeapBlockHeader *ptr;                         // 0x4
};    // 0x8 bytes
typedef struct rxHeapSuperBlockDescriptor rxHeapSuperBlockDescriptor;
struct rxHeapSuperBlockDescriptor {
    void *start;                                    // 0x0
    RwUInt32 size;                                  // 0x4
    rxHeapSuperBlockDescriptor *next;               // 0x8
};    // 0xC bytes
typedef struct RxHeap RxHeap;
struct RxHeap {
    RwUInt32 superBlockSize;                        // 0x0
    rxHeapSuperBlockDescriptor *head;               // 0x4
    rxHeapBlockHeader *headBlock;                   // 0x8
    rxHeapFreeBlock *freeBlocks;                    // 0xC
    RwUInt32 entriesAlloced;                        // 0x10
    RwUInt32 entriesUsed;                           // 0x14
};    // 0x18 bytes
struct rxHeapBlockHeader {
    rxHeapBlockHeader *prev;                        // 0x0
    rxHeapBlockHeader *next;                        // 0x4
    RwUInt32 size;                                  // 0x8
    rxHeapFreeBlock *freeEntry;                     // 0xC
    RwUInt32 pad[4];                                // 0x10
};    // 0x20 bytes
typedef int (*vecSprintfFunc)();
typedef int (*vecVsprintfFunc)();
typedef RwChar *(*vecStrcpyFunc)();
typedef RwChar *(*vecStrncpyFunc)();
typedef RwChar *(*vecStrcatFunc)();
typedef RwChar *(*vecStrncatFunc)();
typedef RwChar *(*vecStrrchrFunc)();
typedef RwChar *(*vecStrchrFunc)();
typedef RwChar *(*vecStrstrFunc)();
typedef int (*vecStrcmpFunc)();
typedef int (*vecStricmpFunc)();
typedef size_t (*vecStrlenFunc)();
typedef RwChar *(*vecStruprFunc)();
typedef RwChar *(*vecStrlwrFunc)();
typedef RwChar *(*vecStrtokFunc)();
typedef int (*vecSscanfFunc)();
typedef struct RwStringFunctions RwStringFunctions;
struct RwStringFunctions {
    vecSprintfFunc vecSprintf;                      // 0x0
    vecVsprintfFunc vecVsprintf;                    // 0x4
    vecStrcpyFunc vecStrcpy;                        // 0x8
    vecStrncpyFunc vecStrncpy;                      // 0xC
    vecStrcatFunc vecStrcat;                        // 0x10
    vecStrncatFunc vecStrncat;                      // 0x14
    vecStrrchrFunc vecStrrchr;                      // 0x18
    vecStrchrFunc vecStrchr;                        // 0x1C
    vecStrstrFunc vecStrstr;                        // 0x20
    vecStrcmpFunc vecStrcmp;                        // 0x24
    vecStricmpFunc vecStricmp;                      // 0x28
    vecStrlenFunc vecStrlen;                        // 0x2C
    vecStruprFunc vecStrupr;                        // 0x30
    vecStrlwrFunc vecStrlwr;                        // 0x34
    vecStrtokFunc vecStrtok;                        // 0x38
    vecSscanfFunc vecSscanf;                        // 0x3C
};    // 0x40 bytes
typedef enum RwErrorCodePlugin_errcore RwErrorCodePlugin_errcore;
typedef struct RwResEntry RwResEntry;
typedef void (*RwResEntryDestroyNotify)();
struct RwResEntry {
    RwLLLink link;                                  // 0x0
    RwInt32 size;                                   // 0x8
    void *owner;                                    // 0xC
    RwResEntry **ownerRef;                          // 0x10
    RwResEntryDestroyNotify destroyNotify;          // 0x14
};    // 0x18 bytes
typedef enum rwResEntryMemoryPool rwResEntryMemoryPool;
typedef struct RwMemoryFunctions RwMemoryFunctions;
struct RwMemoryFunctions {
    void *(*rwmalloc)();                            // 0x0
    void (*rwfree)();                               // 0x4
    void *(*rwrealloc)();                           // 0x8
    void *(*rwcalloc)();                            // 0xC
};    // 0x10 bytes
typedef struct RwFreeBlock RwFreeBlock;
struct RwFreeBlock {
    RwFreeBlock *nextBlock;                         // 0x0
};    // 0x4 bytes
typedef struct RwFreeList RwFreeList;
struct RwFreeList {
    void **freeListStack;                           // 0x0
    void **freeListStackTop;                        // 0x4
    RwFreeBlock *firstBlock;                        // 0x8
    RwInt32 blockSize;                              // 0xC
    RwInt32 entrySize;                              // 0x10
    RwInt32 alignmentMinusOne;                      // 0x14
    RwInt32 entriesPerBlock;                        // 0x18
    RwInt32 entriesAllocated;                       // 0x1C
    RwLLLink lFreeList;                             // 0x20
};    // 0x28 bytes
typedef void (*RwFreeListCallBack)();
typedef void *(*RwMemoryAllocFn)();
typedef RwFreeList *(*RwMemoryFreeFn)();
typedef struct RxClusterDefinition RxClusterDefinition;
struct RxClusterDefinition {
    RwChar *name;                                   // 0x0
    RwUInt32 defaultStride;                         // 0x4
    RwUInt32 defaultAttributes;                     // 0x8
    char *attributeSet;                             // 0xC
};    // 0x10 bytes
typedef struct rxReq rxReq;
typedef enum RxClusterValidityReq RxClusterValidityReq;
typedef enum RxClusterValid RxClusterValid;
typedef struct RxOutputSpec RxOutputSpec;
struct RxOutputSpec {
    RwChar *name;                                   // 0x0
    RxClusterValid *outputClusters;                 // 0x4
    RxClusterValid allOtherClusters;                // 0x8
};    // 0xC bytes
typedef struct RxClusterRef RxClusterRef;
typedef enum RxClusterForcePresent RxClusterForcePresent;
struct RxClusterRef {
    RxClusterDefinition *clusterDef;                // 0x0
    RxClusterForcePresent forcePresent;             // 0x4
    RwUInt32 reserved;                              // 0x8
};    // 0xC bytes
typedef struct RxIoSpec RxIoSpec;
struct RxIoSpec {
    RwUInt32 numClustersOfInterest;                 // 0x0
    RxClusterRef *clustersOfInterest;               // 0x4
    RxClusterValidityReq *inputRequirements;        // 0x8
    RwUInt32 numOutputs;                            // 0xC
    RxOutputSpec *outputs;                          // 0x10
};    // 0x14 bytes
typedef struct RxNodeMethods RxNodeMethods;
typedef RwUInt32 (*RxConfigMsgHandlerFn)();
typedef RwBool (*RxNodeBodyFn)();
typedef RwBool (*RxNodeInitFn)();
typedef void (*RxNodeTermFn)();
typedef RwBool (*RxPipelineNodeConfigFn)();
typedef RwBool (*RxPipelineNodeInitFn)();
typedef void (*RxPipelineNodeTermFn)();
struct RxNodeMethods {
    RxNodeBodyFn nodeBody;                          // 0x0
    RxNodeInitFn nodeInit;                          // 0x4
    RxNodeTermFn nodeTerm;                          // 0x8
    RxPipelineNodeInitFn pipelineNodeInit;          // 0xC
    RxPipelineNodeTermFn pipelineNodeTerm;          // 0x10
    RxPipelineNodeConfigFn pipelineNodeConfig;      // 0x14
    RxConfigMsgHandlerFn configMsgHandler;          // 0x18
};    // 0x1C bytes
typedef struct RxNodeDefinition RxNodeDefinition;
typedef enum RxNodeDefEditable RxNodeDefEditable;
struct RxNodeDefinition {
    RwChar *name;                                   // 0x0
    RxNodeMethods nodeMethods;                      // 0x4
    RxIoSpec io;                                    // 0x20
    RwUInt32 pipelineNodePrivateDataSize;           // 0x34
    RxNodeDefEditable editable;                     // 0x38
    RwInt32 InputPipesCnt;                          // 0x3C
};    // 0x40 bytes
typedef struct RxCluster RxCluster;
typedef struct RxPipelineCluster RxPipelineCluster;
struct RxCluster {
    RwUInt16 flags;                                 // 0x0
    RwUInt16 stride;                                // 0x2
    void *data;                                     // 0x4
    void *currentData;                              // 0x8
    RwUInt32 numAlloced;                            // 0xC
    RwUInt32 numUsed;                               // 0x10
    RxPipelineCluster *clusterRef;                  // 0x14
    RwUInt32 attributes;                            // 0x18
};    // 0x1C bytes
struct RxPipelineCluster {
    RxClusterDefinition *clusterRef;                // 0x0
    RwUInt32 creationAttributes;                    // 0x4
};    // 0x8 bytes
typedef struct RxPacket RxPacket;
typedef struct RxPipeline RxPipeline;
struct RxPacket {
    RwUInt16 flags;                                 // 0x0
    RwUInt16 numClusters;                           // 0x2
    RxPipeline *pipeline;                           // 0x4
    RwUInt32 *inputToClusterSlot;                   // 0x8
    RwUInt32 *slotsContinue;                        // 0xC
    RxPipelineCluster **slotClusterRefs;            // 0x10
    RxCluster clusters[1];                          // 0x14
};    // 0x30 bytes
typedef struct RxPipelineNode RxPipelineNode;
typedef struct RxPipelineNodeTopSortData RxPipelineNodeTopSortData;
struct RxPipelineNode {
    RxNodeDefinition *nodeDef;                      // 0x0
    RwUInt32 numOutputs;                            // 0x4
    RwUInt32 *outputs;                              // 0x8
    RxPipelineCluster **slotClusterRefs;            // 0xC
    RwUInt32 *slotsContinue;                        // 0x10
    void *privateData;                              // 0x14
    RwUInt32 *inputToClusterSlot;                   // 0x18
    RxPipelineNodeTopSortData *topSortData;         // 0x1C
};    // 0x20 bytes
struct RxPipelineNodeTopSortData {
    RwUInt32 numIns;                                // 0x0
    RwUInt32 numInsVisited;                         // 0x4
    rxReq *req;                                     // 0x8
    void *initialisationData;                       // 0xC
    RwUInt32 initialisationDataSize;                // 0x10
};    // 0x14 bytes
typedef struct RxPipelineNode RxPipelineNodeInstance;
typedef struct RxPipelineNodeParam RxPipelineNodeParam;
struct RxPipelineNodeParam {
    void *dataParam;                                // 0x0
    RxHeap *heap;                                   // 0x4
};    // 0x8 bytes
typedef struct RxExecutionContext RxExecutionContext;
struct RxExecutionContext {
    RxPipeline *pipeline;                           // 0x0
    RxPipelineNode *currentNode;                    // 0x4
    RwInt32 exitCode;                               // 0x8
    RwUInt32 pad;                                   // 0xC
    RxPipelineNodeParam params;                     // 0x10
};    // 0x18 bytes
typedef struct RxPipelineRequiresCluster RxPipelineRequiresCluster;
struct RxPipelineRequiresCluster {
    RxClusterDefinition *clusterDef;                // 0x0
    RxClusterValidityReq rqdOrOpt;                  // 0x4
    RwUInt32 slotIndex;                             // 0x8
};    // 0xC bytes
typedef enum rxEmbeddedPacketState rxEmbeddedPacketState;
struct RxPipeline {
    RwBool locked;                                  // 0x0
    RwUInt32 numNodes;                              // 0x4
    RxPipelineNode *nodes;                          // 0x8
    void *nodesBlock;                               // 0xC
    RwUInt32 packetNumClusterSlots;                 // 0x10
    rxEmbeddedPacketState embeddedPacketState;      // 0x14
    RxPacket *embeddedPacket;                       // 0x18
    RwUInt32 numInputRequirements;                  // 0x1C
    RxPipelineRequiresCluster *inputRequirements;   // 0x20
    RwUInt32 *superBlock;                           // 0x24
    RwUInt32 entryPoint;                            // 0x28
};    // 0x2C bytes
typedef RxPipelineNode *(*RxPipelineNodeOutputCallBack)();
typedef RwUInt32 *RxNodeOutput;
typedef RxPipelineNode *RxNodeInput;
typedef RxPipeline RxLockedPipe;
typedef struct RxNodeCloneInitData RxNodeCloneInitData;
struct RxNodeCloneInitData {
    RwUInt32 numModes;                              // 0x0
    RwUInt32 numOutputs;                            // 0x4
    RwUInt32 *modeSizes;                            // 0x8
    RwUInt32 **modes;                               // 0xC
};    // 0x10 bytes
typedef struct RxNodeCloneData RxNodeCloneData;
struct RxNodeCloneData {
    RwBool optimized;                               // 0x0
    RwUInt32 currentMode;                           // 0x4
    RxNodeCloneInitData *data;                      // 0x8
};    // 0xC bytes
typedef enum RwStreamType RwStreamType;
typedef enum RwStreamAccessType RwStreamAccessType;
struct RwStreamMemory {
    RwUInt32 position;                              // 0x0
    RwUInt32 nSize;                                 // 0x4
    RwUInt8 *memBlock;                              // 0x8
};    // 0xC bytes
typedef struct RwStreamMemory RwStreamMemory;
struct RwStreamFile {
    void *fpFile;                                   // 0x0
};    // 0x4 bytes
typedef struct RwStreamFile RwStreamFile;
typedef RwBool (*rwCustomStreamFnClose)();
typedef RwUInt32 (*rwCustomStreamFnRead)();
typedef RwBool (*rwCustomStreamFnWrite)();
typedef RwBool (*rwCustomStreamFnSkip)();
struct RwStreamCustom {
    rwCustomStreamFnClose sfnclose;                 // 0x0
    rwCustomStreamFnRead sfnread;                   // 0x4
    rwCustomStreamFnWrite sfnwrite;                 // 0x8
    rwCustomStreamFnSkip sfnskip;                   // 0xC
    void *data;                                     // 0x10
};    // 0x14 bytes
typedef struct RwStreamCustom RwStreamCustom;
union RwStreamUnion {
    RwStreamMemory memory;
    RwStreamFile file;
    RwStreamCustom custom;
};    // 0x14 bytes
typedef union RwStreamUnion RwStreamUnion;
struct RwStream {
    RwStreamType type;                              // 0x0
    RwStreamAccessType accessType;                  // 0x4
    RwInt32 position;                               // 0x8
    RwStreamUnion Type;                             // 0xC
    RwBool rwOwned;                                 // 0x20
};    // 0x24 bytes
typedef struct RwStream RwStream;
struct RwMemory {
    RwUInt8 *start;                                 // 0x0
    RwUInt32 length;                                // 0x4
};    // 0x8 bytes
typedef struct RwMemory RwMemory;
typedef RwStream *(*RwPluginDataChunkWriteCallBack)();
typedef RwStream *(*RwPluginDataChunkReadCallBack)();
typedef RwInt32 (*RwPluginDataChunkGetSizeCallBack)();
typedef RwBool (*RwPluginDataChunkAlwaysCallBack)();
typedef void *(*RwPluginObjectConstructor)();
typedef void *(*RwPluginObjectCopy)();
typedef void *(*RwPluginObjectDestructor)();
typedef void *(*RwPluginErrorStrCallBack)();
typedef struct RwPluginRegistry RwPluginRegistry;
typedef struct RwPluginRegEntry RwPluginRegEntry;
struct RwPluginRegistry {
    RwInt32 sizeOfStruct;                           // 0x0
    RwInt32 origSizeOfStruct;                       // 0x4
    RwInt32 maxSizeOfStruct;                        // 0x8
    RwInt32 staticAlloc;                            // 0xC
    RwPluginRegEntry *firstRegEntry;                // 0x10
    RwPluginRegEntry *lastRegEntry;                 // 0x14
};    // 0x18 bytes
struct RwPluginRegEntry {
    RwInt32 offset;                                 // 0x0
    RwInt32 size;                                   // 0x4
    RwUInt32 pluginID;                              // 0x8
    RwPluginDataChunkReadCallBack readCB;           // 0xC
    RwPluginDataChunkWriteCallBack writeCB;         // 0x10
    RwPluginDataChunkGetSizeCallBack getSizeCB;     // 0x14
    RwPluginDataChunkAlwaysCallBack alwaysCB;       // 0x18
    RwPluginObjectConstructor constructCB;          // 0x1C
    RwPluginObjectDestructor destructCB;            // 0x20
    RwPluginObjectCopy copyCB;                      // 0x24
    RwPluginErrorStrCallBack errStrCB;              // 0x28
    RwPluginRegEntry *nextRegEntry;                 // 0x2C
    RwPluginRegEntry *prevRegEntry;                 // 0x30
    RwPluginRegistry *parentRegistry;               // 0x34
};    // 0x38 bytes
typedef enum RwRasterLockMode RwRasterLockMode;
typedef enum RwRasterFlipMode RwRasterFlipMode;
typedef enum RwRasterType RwRasterType;
typedef enum RwRasterFormat RwRasterFormat;
typedef enum RwRasterPrivateFlag RwRasterPrivateFlag;
typedef struct RwRaster RwRaster;
struct RwRaster {
    RwRaster *parent;                               // 0x0
    RwUInt8 *cpPixels;                              // 0x4
    RwUInt8 *palette;                               // 0x8
    RwInt32 width;                                  // 0xC
    RwInt32 height;                                 // 0x10
    RwInt32 depth;                                  // 0x14
    RwInt32 stride;                                 // 0x18
    RwInt16 nOffsetX;                               // 0x1C
    RwInt16 nOffsetY;                               // 0x1E
    RwUInt8 cType;                                  // 0x20
    RwUInt8 cFlags;                                 // 0x21
    RwUInt8 privateFlags;                           // 0x22
    RwUInt8 cFormat;                                // 0x23
    RwUInt8 *originalPixels;                        // 0x24
    RwInt32 originalWidth;                          // 0x28
    RwInt32 originalHeight;                         // 0x2C
    RwInt32 originalStride;                         // 0x30
};    // 0x34 bytes
typedef enum RwOpCombineType RwOpCombineType;
typedef enum RwMatrixType RwMatrixType;
typedef enum RwMatrixFlag RwMatrixFlag;
typedef enum RwMatrixOptimizations RwMatrixOptimizations;
typedef struct RwMatrix RwMatrix;
/* PS2 matrix alignment inferred from ImmInstanceNode and the mesh cluster stride. */
struct __attribute__((aligned(8))) RwMatrix {
    RwV3d right;                                    // 0x0
    RwUInt32 flags;                                 // 0xC
    RwV3d up;                                       // 0x10
    RwUInt32 pad1;                                  // 0x1C
    RwV3d at;                                       // 0x20
    RwUInt32 pad2;                                  // 0x2C
    RwV3d pos;                                      // 0x30
    RwUInt32 pad3;                                  // 0x3C
};    // 0x40 bytes
typedef void (*rwMatrixMultFn)();
typedef struct RwSList RwSList;
struct RwSList {
    RwUInt8 *listElements;                          // 0x0
    RwInt32 numElementsFilled;                      // 0x4
    RwInt32 numElementsAlloced;                     // 0x8
    RwInt32 entrySize;                              // 0xC
};    // 0x10 bytes
typedef RwBool (*rwFnFexist)();
typedef void *(*rwFnFopen)();
typedef int (*rwFnFclose)();
typedef size_t (*rwFnFread)();
typedef size_t (*rwFnFwrite)();
typedef RwChar *(*rwFnFgets)();
typedef int (*rwFnFputs)();
typedef int (*rwFnFeof)();
typedef int (*rwFnFseek)();
typedef int (*rwFnFflush)();
typedef int (*rwFnFtell)();
typedef struct RwFileFunctions RwFileFunctions;
struct RwFileFunctions {
    rwFnFexist rwfexist;                            // 0x0
    rwFnFopen rwfopen;                              // 0x4
    rwFnFclose rwfclose;                            // 0x8
    rwFnFread rwfread;                              // 0xC
    rwFnFwrite rwfwrite;                            // 0x10
    rwFnFgets rwfgets;                              // 0x14
    rwFnFputs rwfputs;                              // 0x18
    rwFnFeof rwfeof;                                // 0x1C
    rwFnFseek rwfseek;                              // 0x20
    rwFnFflush rwfflush;                            // 0x24
    rwFnFtell rwftell;                              // 0x28
};    // 0x2C bytes
typedef enum rwFramePrivateFlags rwFramePrivateFlags;
typedef struct RwFrame RwFrame;
struct RwFrame {
    RwObject object;                                // 0x0
    RwUInt8 pad0[8];                                // 0x8
    RwMatrix modelling;                             // 0x10
    RwMatrix ltm;                                   // 0x50
    RwLLLink inDirtyListLink;                       // 0x90
    RwLinkList objectList;                          // 0x98
    RwFrame *child;                                 // 0xA0
    RwFrame *next;                                  // 0xA4
    RwFrame *root;                                  // 0xA8
};    // 0xAC bytes
typedef RwFrame *(*RwFrameCallBack)();
typedef struct RwObjectHasFrame RwObjectHasFrame;
typedef RwObjectHasFrame *(*RwObjectHasFrameSyncFunction)();
struct RwObjectHasFrame {
    RwObject object;                                // 0x0
    RwLLLink lFrame;                                // 0x8
    RwObjectHasFrameSyncFunction sync;              // 0x10
};    // 0x14 bytes
typedef struct RwError RwError;
struct RwError {
    RwInt32 pluginID;                               // 0x0
    RwInt32 errorCode;                              // 0x4
};    // 0x8 bytes
typedef enum RwErrorCodeCommon RwErrorCodeCommon;
typedef enum RwDebugType RwDebugType;
typedef void (*RwDebugHandler)();
typedef struct RwRGBAReal RwRGBAReal;
struct RwRGBAReal {
    RwReal red;                                     // 0x0
    RwReal green;                                   // 0x4
    RwReal blue;                                    // 0x8
    RwReal alpha;                                   // 0xC
};    // 0x10 bytes
typedef struct RwRGBA RwRGBA;
struct RwRGBA {
    RwUInt8 red;                                    // 0x0
    RwUInt8 green;                                  // 0x1
    RwUInt8 blue;                                   // 0x2
    RwUInt8 alpha;                                  // 0x3
};    // 0x4 bytes
typedef struct RwSky2DVertexFields RwSky2DVertexFields;
struct RwSky2DVertexFields {
    RwV3d scrVertex;                                // 0x0
    RwReal camVertex_z;                             // 0xC
    RwReal u;                                       // 0x10
    RwReal v;                                       // 0x14
    RwReal recipZ;                                  // 0x18
    RwReal pad1;                                    // 0x1C
    RwRGBAReal color;                               // 0x20
    RwV3d objNormal;                                // 0x30
    RwReal pad2;                                    // 0x3C
};    // 0x40 bytes
typedef union RwSky2DVertexAlignmentOverlay RwSky2DVertexAlignmentOverlay;
union RwSky2DVertexAlignmentOverlay {
    RwSky2DVertexFields els;
    u_long128 qWords[4];
};    // 0x40 bytes
typedef struct RwSky2DVertex RwSky2DVertex;
struct RwSky2DVertex {
    RwSky2DVertexAlignmentOverlay u;                // 0x0
};    // 0x40 bytes
typedef RwSky2DVertex RwIm2DVertex;
typedef RwUInt16 RxVertexIndex;
typedef RxVertexIndex RwImVertexIndex;
typedef struct RwSkyMetrics RwSkyMetrics;
struct RwSkyMetrics {
    RwUInt32 profTotal;                             // 0x0
    RwUInt32 vu1Running;                            // 0x4
    RwUInt32 dma1Running;                           // 0x8
    RwUInt32 dma2Running;                           // 0xC
    RwUInt32 vSyncsSinceLastFlip;                   // 0x10
    RwUInt64 flipPktTime;                           // 0x18
    RwUInt32 totalVSyncsOverPeriod;                 // 0x20
    RwUInt32 curFrame;                              // 0x24
    RwUInt32 frameProfTotal[8];                     // 0x28
    RwUInt32 frameVu1Running[8];                    // 0x48
    RwUInt32 frameDma1Running[8];                   // 0x68
    RwUInt32 frameDma2Running[8];                   // 0x88
    RwUInt32 frameVSyncsOverPeriod[8];              // 0xA8
    RwUInt32 lastFrameVSyncCount;                   // 0xC8
    RwUInt64 flipPktToFlipTime;                     // 0xD0
};    // 0xD8 bytes
typedef struct _rwSkyTwoCircuit _rwSkyTwoCircuit;
struct _rwSkyTwoCircuit {
    u_long128 dmaDisp1[4];                          // 0x0
    u_long128 dmaDisp2[4];                          // 0x40
    tGS_DISPFB1 dispfb10;                           // 0x80
    tGS_DISPLAY1 display10;                         // 0x88
    tGS_DISPFB1 dispfb11;                           // 0x90
    tGS_DISPLAY1 display11;                         // 0x98
} __attribute__((aligned(64)));    // 0xC0 bytes
typedef RwV3d *(*rwVectorMultFn)();
typedef union RxColorUnion RxColorUnion;
union RxColorUnion {
    RwRGBA preLitColor;
    RwRGBA color;
};    // 0x4 bytes
typedef struct RxObjSpace3DVertex RxObjSpace3DVertex;
struct RxObjSpace3DVertex {
    RwV3d objVertex;                                // 0x0
    RxColorUnion c;                                 // 0xC
    RwV3d objNormal;                                // 0x10
    RwReal u;                                       // 0x1C
    RwReal v;                                       // 0x20
};    // 0x24 bytes
typedef RxObjSpace3DVertex RxObjSpace3DLitVertex;
typedef RwIm2DVertex RxScrSpace2DVertex;
typedef RxObjSpace3DLitVertex RwIm3DVertex;
typedef enum RwRenderState RwRenderState;
typedef enum RwShadeMode RwShadeMode;
typedef enum RwTextureFilterMode RwTextureFilterMode;
typedef enum RwFogType RwFogType;
typedef enum RwBlendFunction RwBlendFunction;
typedef enum RwTextureAddressMode RwTextureAddressMode;
typedef enum RwStencilOperation RwStencilOperation;
typedef enum RwStencilFunction RwStencilFunction;
typedef enum RwPrimitiveType RwPrimitiveType;
typedef enum RxRenderStateFlag RxRenderStateFlag;
typedef struct RxRenderStateVector RxRenderStateVector;
struct RxRenderStateVector {
    RwUInt32 Flags;                                 // 0x0
    RwShadeMode ShadeMode;                          // 0x4
    RwBlendFunction SrcBlend;                       // 0x8
    RwBlendFunction DestBlend;                      // 0xC
    RwRaster *TextureRaster;                        // 0x10
    RwTextureAddressMode AddressModeU;              // 0x14
    RwTextureAddressMode AddressModeV;              // 0x18
    RwTextureFilterMode FilterMode;                 // 0x1C
    RwRGBA BorderColor;                             // 0x20
    RwFogType FogType;                              // 0x24
    RwRGBA FogColor;                                // 0x28
    RwUInt8 *FogTable;                              // 0x2C
};    // 0x30 bytes
typedef struct RxNodeUVInterpSettings RxNodeUVInterpSettings;
struct RxNodeUVInterpSettings {
    RwBool uvInterpOn;                              // 0x0
    RxRenderStateVector state;                      // 0x4
};    // 0x34 bytes
typedef enum RwImageFlag RwImageFlag;
typedef struct RwImage RwImage;
struct RwImage {
    RwInt32 flags;                                  // 0x0
    RwInt32 width;                                  // 0x4
    RwInt32 height;                                 // 0x8
    RwInt32 depth;                                  // 0xC
    RwInt32 stride;                                 // 0x10
    RwUInt8 *cpPixels;                              // 0x14
    RwRGBA *palette;                                // 0x18
};    // 0x1C bytes
typedef RwImage *(*RwImageCallBackRead)();
typedef RwImage *(*RwImageCallBackWrite)();
typedef struct RwTexDictionary RwTexDictionary;
struct RwTexDictionary {
    RwObject object;                                // 0x0
    RwLinkList texturesInDict;                      // 0x8
    RwLLLink lInInstance;                           // 0x10
};    // 0x18 bytes
typedef struct RwTexture RwTexture;
struct RwTexture {
    RwRaster *raster;                               // 0x0
    RwTexDictionary *dict;                          // 0x4
    RwLLLink lInDictionary;                         // 0x8
    RwChar name[32];                                // 0x10
    RwChar mask[32];                                // 0x30
    RwInt32 refCount;                               // 0x50
    RwTextureFilterMode filtering;                  // 0x54
    RwTextureAddressMode addressingU;               // 0x58
    RwTextureAddressMode addressingV;               // 0x5C
};    // 0x60 bytes
typedef RwTexture *(*RwTextureCallBackRead)();
typedef RwTexture *(*RwTextureCallBack)();
typedef RwRaster *(*RwTextureCallBackMipmapGeneration)();
typedef RwBool (*RwTextureCallBackMipmapName)();
typedef enum RpSkyRenderState RpSkyRenderState;
typedef enum RwClipFlag RwClipFlag;
typedef struct RxCamSpace3DVertex RxCamSpace3DVertex;
struct RxCamSpace3DVertex {
    RwV3d cameraVertex;                             // 0x0
    RwUInt8 clipFlags;                              // 0xC
    RwUInt8 pad[3];                                 // 0xD
    RwRGBAReal col;                                 // 0x10
    RwReal u;                                       // 0x20
    RwReal v;                                       // 0x24
};    // 0x28 bytes
typedef RxCamSpace3DVertex RwCameraVertex;
typedef enum RxGeometryFlag RxGeometryFlag;
typedef struct RxMeshStateVector RxMeshStateVector;
struct RxMeshStateVector {
    RwInt32 Flags;                                  // 0x0
    void *SourceObject;                             // 0x4
    RwMatrix Obj2World __attribute__((aligned(16))); // 0x10
    RwMatrix Obj2Cam;                               // 0x50
    RwSurfaceProperties SurfaceProperties;          // 0x90
    RwTexture *Texture;                             // 0x9C
    RwRGBA MatCol;                                  // 0xA0
    RxPipeline *Pipeline;                           // 0xA4
    RwPrimitiveType PrimType;                       // 0xA8
    RwUInt32 NumElements;                           // 0xAC
    RwUInt32 NumVertices;                           // 0xB0
    RwInt32 ClipFlagsOr;                            // 0xB4
    RwInt32 ClipFlagsAnd;                           // 0xB8
    void *SourceMesh;                               // 0xBC
    void *DataObject;                               // 0xC0
};    // 0xD0 bytes
typedef struct RxScatter RxScatter;
struct RxScatter {
    RxPipeline *pipeline;                           // 0x0
    RxPipelineNode *node;                           // 0x4
};    // 0x8 bytes
typedef struct RxInterp RxInterp;
struct RxInterp {
    RxVertexIndex originalVert;                     // 0x0
    RxVertexIndex parentVert1;                      // 0x2
    RxVertexIndex parentVert2;                      // 0x4
    RwReal interp;                                  // 0x8
};    // 0xC bytes
typedef struct RxUV RxUV;
struct RxUV {
    RwReal u;                                       // 0x0
    RwReal v;                                       // 0x4
};    // 0x8 bytes
typedef struct RxTriPlane RxTriPlane;
struct RxTriPlane {
    RwUInt32 N;                                     // 0x0
    RwReal w;                                       // 0x4
};    // 0x8 bytes
typedef struct RxVStep RxVStep;
struct RxVStep {
    RwUInt8 step;                                   // 0x0
};    // 0x1 bytes
typedef RwV3d RxCamNorm;
typedef enum RwIm3DTransformFlags RwIm3DTransformFlags;
typedef struct rwImmediGlobals rwImmediGlobals;
typedef struct rwIm3DPool rwIm3DPool;
typedef struct rwIm3DPoolStash rwIm3DPoolStash;
struct rwIm3DPoolStash {
    RwUInt32 flags;                                 // 0x0
    RwMatrix *ltm;                                  // 0x4
    RwUInt32 numVerts;                              // 0x8
    RxObjSpace3DVertex *objVerts;                   // 0xC
    RxCamSpace3DVertex *camVerts;                   // 0x10
    RxScrSpace2DVertex *devVerts;                   // 0x14
    RxMeshStateVector *meshState;                   // 0x18
    RxRenderStateVector *renderState;               // 0x1C
    RxPipeline *pipeline;                           // 0x20
    RwPrimitiveType primType;                       // 0x24
    RxVertexIndex *indices;                         // 0x28
    RwUInt32 numIndices;                            // 0x2C
};    // 0x30 bytes
struct rwIm3DPool {
    RwUInt16 numElements;                           // 0x0
    RwUInt16 pad;                                   // 0x2
    void *elements;                                 // 0x4
    RwInt32 stride;                                 // 0x8
    rwIm3DPoolStash stash;                          // 0xC
};    // 0x3C bytes
typedef struct rwIm3DRenderPipelines rwIm3DRenderPipelines;
struct rwIm3DRenderPipelines {
    RxPipeline *triList;                            // 0x0
    RxPipeline *triFan;                             // 0x4
    RxPipeline *triStrip;                           // 0x8
    RxPipeline *lineList;                           // 0xC
    RxPipeline *polyLine;                           // 0x10
    RxPipeline *pointList;                          // 0x14
};    // 0x18 bytes
struct rwImmediGlobals {
    RxPipeline *genericIm3DTransformPipeline;       // 0x0
    rwIm3DRenderPipelines genericIm3DRenderPipelines;// 0x4
    RxPipeline *im3DTransformPipeline;              // 0x1C
    rwIm3DRenderPipelines im3DRenderPipelines;      // 0x20
    RxPipeline *platformIm3DTransformPipeline;      // 0x38
    rwIm3DRenderPipelines platformIm3DRenderPipelines;// 0x3C
    rwIm3DPool curPool;                             // 0x54
};    // 0x90 bytes
typedef enum RwCoreDeviceSystemFn RwCoreDeviceSystemFn;
typedef RwBool (*RwStandardFunc)();
typedef struct RwEngineOpenParams RwEngineOpenParams;
struct RwEngineOpenParams {
    void *displayID;                                // 0x0
};    // 0x4 bytes
typedef RwBool (*RwSystemFunc)();
typedef RwBool (*RwRenderStateSetFunction)();
typedef RwBool (*RwRenderStateGetFunction)();
typedef RwBool (*RwIm2DRenderLineFunction)();
typedef RwBool (*RwIm2DRenderTriangleFunction)();
typedef RwBool (*RwIm2DRenderPrimitiveFunction)();
typedef RwBool (*RwIm2DRenderIndexedPrimitiveFunction)();
typedef RwBool (*RwIm3DRenderLineFunction)();
typedef RwBool (*RwIm3DRenderTriangleFunction)();
typedef RwBool (*RwIm3DRenderPrimitiveFunction)();
typedef RwBool (*RwIm3DRenderIndexedPrimitiveFunction)();
typedef struct RwDevice RwDevice;
struct RwDevice {
    RwReal gammaCorrection;                         // 0x0
    RwSystemFunc fpSystem;                          // 0x4
    RwReal zBufferNear;                             // 0x8
    RwReal zBufferFar;                              // 0xC
    RwRenderStateSetFunction fpRenderStateSet;      // 0x10
    RwRenderStateGetFunction fpRenderStateGet;      // 0x14
    RwIm2DRenderLineFunction fpIm2DRenderLine;      // 0x18
    RwIm2DRenderTriangleFunction fpIm2DRenderTriangle;// 0x1C
    RwIm2DRenderPrimitiveFunction fpIm2DRenderPrimitive;// 0x20
    RwIm2DRenderIndexedPrimitiveFunction fpIm2DRenderIndexedPrimitive;// 0x24
    RwIm3DRenderLineFunction fpIm3DRenderLine;      // 0x28
    RwIm3DRenderTriangleFunction fpIm3DRenderTriangle;// 0x2C
    RwIm3DRenderPrimitiveFunction fpIm3DRenderPrimitive;// 0x30
    RwIm3DRenderIndexedPrimitiveFunction fpIm3DRenderIndexedPrimitive;// 0x34
};    // 0x38 bytes
typedef struct RwMetrics RwMetrics;
struct RwMetrics {
    RwUInt32 numTriangles;                          // 0x0
    RwUInt32 numProcTriangles;                      // 0x4
    RwUInt32 numVertices;                           // 0x8
    RwUInt32 numTextureUploads;                     // 0xC
    RwUInt32 sizeTextureUploads;                    // 0x10
    RwUInt32 numResourceAllocs;                     // 0x14
    void *devSpecificMetrics;                       // 0x18
};    // 0x1C bytes
typedef struct RwSubSystemInfo RwSubSystemInfo;
struct RwSubSystemInfo {
    RwChar name[80];                                // 0x0
};    // 0x50 bytes
typedef enum RwVideoModeFlag RwVideoModeFlag;
typedef struct RwVideoMode RwVideoMode;
struct RwVideoMode {
    RwInt32 width;                                  // 0x0
    RwInt32 height;                                 // 0x4
    RwInt32 depth;                                  // 0x8
    RwVideoModeFlag flags;                          // 0xC
};    // 0x10 bytes
typedef enum RwEngineInitFlag RwEngineInitFlag;
typedef enum RwEngineStatus RwEngineStatus;
typedef struct RwGlobals RwGlobals;
struct RwGlobals {
    void *curCamera;                                // 0x0
    void *curWorld;                                 // 0x4
    RwUInt16 renderFrame;                           // 0x8
    RwUInt16 collisionFrame;                        // 0xA
    RwUInt16 lightFrame;                            // 0xC
    RwUInt16 pad;                                   // 0xE
    RwDevice dOpenDevice;                           // 0x10
    RwStandardFunc stdFunc[29];                     // 0x48
    RwLinkList dirtyFrameList;                      // 0xBC
    RwFileFunctions fileFuncs;                      // 0xC4
    RwStringFunctions stringFuncs;                  // 0xF0
    RwMemoryFunctions memoryFuncs;                  // 0x130
    RwMemoryAllocFn memoryAlloc;                    // 0x140
    RwMemoryFreeFn memoryFree;                      // 0x144
    RwMetrics *metrics;                             // 0x148
    RwEngineStatus engineStatus;                    // 0x14C
};    // 0x150 bytes
typedef struct RwModuleInfo RwModuleInfo;
struct RwModuleInfo {
    RwInt32 globalsOffset;                          // 0x0
    RwInt32 numInstances;                           // 0x4
};    // 0x8 bytes
typedef struct rpTextureChunkInfo RwTextureChunkInfo;
struct rpTextureChunkInfo {
    RwTextureFilterMode filtering;                  // 0x0
    RwTextureAddressMode addressing;                // 0x4
};    // 0x8 bytes
typedef enum RwTextureStreamFlags RwTextureStreamFlags;
typedef struct rwStreamMatrix RwMatrixChunkInfo;
struct rwStreamMatrix {
    RwV3d right;                                    // 0x0
    RwV3d up;                                       // 0xC
    RwV3d at;                                       // 0x18
    RwV3d pos;                                      // 0x24
    RwInt32 type;                                   // 0x30
};    // 0x34 bytes
typedef struct rwStreamMatrix rwStreamMatrix;
typedef struct rwFrameList rwFrameList;
struct rwFrameList {
    RwFrame **frames;                               // 0x0
    RwInt32 numFrames;                              // 0x4
};    // 0x8 bytes
typedef struct RwChunkHeaderInfo RwChunkHeaderInfo;
struct RwChunkHeaderInfo {
    RwUInt32 type;                                  // 0x0
    RwUInt32 length;                                // 0x4
    RwUInt32 version;                               // 0x8
    RwBool isComplex;                               // 0xC
};    // 0x10 bytes
typedef struct RwBBox RwBBox;
struct RwBBox {
    RwV3d sup;                                      // 0x0
    RwV3d inf;                                      // 0xC
};    // 0x18 bytes
typedef enum RwCameraClearMode RwCameraClearMode;
typedef enum RwCameraProjection RwCameraProjection;
typedef enum RwFrustumTestResult RwFrustumTestResult;
typedef struct RwCamera RwCamera;
typedef RwCamera *(*RwCameraBeginUpdateFunc)();
typedef RwCamera *(*RwCameraEndUpdateFunc)();
typedef struct RwFrustumPlane RwFrustumPlane;
struct RwFrustumPlane {
    RwPlane plane;                                  // 0x0
    RwUInt8 closestX;                               // 0x10
    RwUInt8 closestY;                               // 0x11
    RwUInt8 closestZ;                               // 0x12
    RwUInt8 pad;                                    // 0x13
};    // 0x14 bytes
struct RwCamera {
    RwObjectHasFrame object;                        // 0x0
    RwCameraProjection projectionType;              // 0x14
    RwCameraBeginUpdateFunc beginUpdate;            // 0x18
    RwCameraEndUpdateFunc endUpdate;                // 0x1C
    RwMatrix viewMatrix;                            // 0x20
    RwRaster *frameBuffer;                          // 0x60
    RwRaster *zBuffer;                              // 0x64
    RwV2d viewWindow;                               // 0x68
    RwV2d recipViewWindow;                          // 0x70
    RwV2d viewOffset;                               // 0x78
    RwReal nearPlane;                               // 0x80
    RwReal farPlane;                                // 0x84
    RwReal fogPlane;                                // 0x88
    RwReal zScale;                                  // 0x8C
    RwReal zShift;                                  // 0x90
    RwUInt16 renderFrame;                           // 0x94
    RwFrustumPlane frustumPlanes[6];                // 0x98
    RwBBox frustumBoundBox;                         // 0x110
    RwV3d frustumCorners[8];                        // 0x128
};    // 0x188 bytes
struct rwPipeGlobals {
    RxRenderStateVector defaultRenderState;         // 0x0
    RwLinkList allPipelines;                        // 0x30
    RxPipeline *currentAtomicPipeline;              // 0x38
    RxPipeline *currentWorldSectorPipeline;         // 0x3C
    RxPipeline *currentMaterialPipeline;            // 0x40
    RxPipeline *genericAtomicPipeline;              // 0x44
    RxPipeline *genericWorldSectorPipeline;         // 0x48
    RxPipeline *genericMaterialPipeline;            // 0x4C
    RxPipeline *platformAtomicPipeline;             // 0x50
    RxPipeline *platformWorldSectorPipeline;        // 0x54
    RxPipeline *platformMaterialPipeline;           // 0x58
    RxPipeline *vanillaAtomicPipeline;              // 0x5C
    RxPipeline *allInOneAtomicPipeline;             // 0x60
    RxPipeline *vanillaWorldSectorPipeline;         // 0x64
    RxPipeline *allInOneWorldSectorPipeline;        // 0x68
};    // 0x6C bytes
typedef struct rwPipeGlobals rwPipeGlobals;
typedef struct rwStreamCamera RwCameraChunkInfo;
struct rwStreamCamera {
    RwV2d viewWindow;                               // 0x0
    RwV2d viewOffset;                               // 0x8
    RwReal nearPlane;                               // 0x10
    RwReal farPlane;                                // 0x14
    RwReal fogPlane;                                // 0x18
    RwUInt32 projection;                            // 0x1C
};    // 0x20 bytes
typedef struct rwStreamCamera rwStreamCamera;
typedef void (*rxWorldApplyLightFunc)();
typedef void (*rxWorldLightingCallback)();
struct rxNodePS2ObjAllInOneData {
    RwBool groupMeshes;                             // 0x0
    rxWorldLightingCallback lightingCallback;       // 0x4
};    // 0x8 bytes
typedef struct rxNodePS2ObjAllInOneData RxNodePS2ObjAllInOneData;
typedef RwBool (*RxNodePS2ManagerInstanceCallBack)();
typedef enum RxPS2ClusterAttrib RxPS2ClusterAttrib;
typedef enum RxPS2ClusterFormatAttrib RxPS2ClusterFormatAttrib;
typedef enum RxPS2ClusterType RxPS2ClusterType;
typedef struct RpMaterialChunkInfo RpMaterialChunkInfo;
struct RpMaterialChunkInfo {
    RwInt32 flags;                                  // 0x0
    RwRGBA color;                                   // 0x4
    RwInt32 unused;                                 // 0x8
    RwBool textured;                                // 0xC
    RwSurfaceProperties surfaceProps;               // 0x10
};    // 0x1C bytes
typedef struct RpMaterialChunkInfo _rpMaterial;
typedef struct RpMaterial RpMaterial;
struct RpMaterial {
    RwTexture *texture;                             // 0x0
    RwRGBA color;                                   // 0x4
    RxPipeline *pipeline;                           // 0x8
    RwSurfaceProperties surfaceProps;               // 0xC
    RwInt16 refCount;                               // 0x18
    RwInt16 pad;                                    // 0x1A
};    // 0x1C bytes
typedef RpMaterial *(*RpMaterialCallBack)();
typedef struct RpMaterialList RpMaterialList;
struct RpMaterialList {
    RpMaterial **materials;                         // 0x0
    RwInt32 numMaterials;                           // 0x4
    RwInt32 space;                                  // 0x8
};    // 0xC bytes
typedef enum RpMeshHeaderFlags RpMeshHeaderFlags;
typedef struct RpBuildMeshTriangle RpBuildMeshTriangle;
struct RpBuildMeshTriangle {
    RwUInt16 vertIndex[3];                          // 0x0
    RpMaterial *material;                           // 0x8
};    // 0xC bytes
typedef struct RpBuildMesh RpBuildMesh;
struct RpBuildMesh {
    RwUInt32 triangleBufferSize;                    // 0x0
    RwUInt32 numTriangles;                          // 0x4
    RpBuildMeshTriangle *meshTriangles;             // 0x8
};    // 0xC bytes
typedef struct RpMesh RpMesh;
struct RpMesh {
    RxVertexIndex *indices;                         // 0x0
    RwUInt32 numIndices;                            // 0x4
    RpMaterial *material;                           // 0x8
};    // 0xC bytes
typedef struct RpMeshHeader RpMeshHeader;
struct RpMeshHeader {
    RwUInt32 flags;                                 // 0x0
    RwUInt16 numMeshes;                             // 0x4
    RwUInt16 serialNum;                             // 0x6
    RwUInt32 totalIndicesInMesh;                    // 0x8
    RwUInt32 firstMeshOffset;                       // 0xC
};    // 0x10 bytes
typedef RpMesh *(*RpMeshCallBack)();
typedef struct RpVertexNormal RpVertexNormal;
struct RpVertexNormal {
    RwInt8 x;                                       // 0x0
    RwInt8 y;                                       // 0x1
    RwInt8 z;                                       // 0x2
    RwUInt8 pad;                                    // 0x3
};    // 0x4 bytes
typedef struct RpPolygon RpPolygon;
struct RpPolygon {
    RwUInt16 matIndex;                              // 0x0
    RwUInt16 vertIndex[3];                          // 0x2
};    // 0x8 bytes
typedef struct RpCollSector RpCollSector;
struct RpCollSector {
    RwUInt8 cType;                                  // 0x0
    RwUInt8 vertex;                                 // 0x1
    RwUInt8 start;                                  // 0x2
};    // 0x3 bytes
typedef struct RpWorldSector RpWorldSector;
struct RpWorldSector {
    RwInt32 type;                                   // 0x0
    RpPolygon *polygons;                            // 0x4
    RwV3d *vertices;                                // 0x8
    RpVertexNormal *normals;                        // 0xC
    RwTexCoords *vertexTexCoords;                   // 0x10
    RwRGBA *preLitLum;                              // 0x14
    RwResEntry *repEntry;                           // 0x18
    RwLinkList collAtomicsInWorldSector;            // 0x1C
    RwLinkList noCollAtomicsInWorldSector;          // 0x24
    RwLinkList lightsInWorldSector;                 // 0x2C
    RwBBox boundingBox;                             // 0x34
    RpCollSector *colSectorRoot;                    // 0x4C
    RpMeshHeader *mesh;                             // 0x50
    RxPipeline *pipeline;                           // 0x54
    RwUInt16 matListWindowBase;                     // 0x58
    RwUInt16 numVertices;                           // 0x5A
    RwUInt16 numPolygons;                           // 0x5C
};    // 0x60 bytes
typedef RpWorldSector *(*RpWorldSectorCallBack)();
typedef struct RpSector RpSector;
struct RpSector {
    RwInt32 type;                                   // 0x0
};    // 0x4 bytes
typedef struct RpPlaneSector RpPlaneSector;
struct RpPlaneSector {
    RwInt32 type;                                   // 0x0
    RwReal value;                                   // 0x4
    RpSector *leftSubTree;                          // 0x8
    RpSector *rightSubTree;                         // 0xC
    RwReal leftValue;                               // 0x10
    RwReal rightValue;                              // 0x14
};    // 0x18 bytes
typedef struct RpWorldVertex RpWorldVertex;
struct RpWorldVertex {
    RwV3d vOC;                                      // 0x0
    RwV3d normal;                                   // 0xC
    RwReal nU;                                      // 0x18
    RwReal nV;                                      // 0x1C
};    // 0x20 bytes
typedef RpMeshHeader *(*RpTriStripMeshCallBack)();
typedef struct RpLightChunkInfo RpLightChunkInfo;
struct RpLightChunkInfo {
    RwReal radius;                                  // 0x0
    RwReal red;                                     // 0x4
    RwReal green;                                   // 0x8
    RwReal blue;                                    // 0xC
    RwReal minusCosAngle;                           // 0x10
    RwUInt32 typeAndFlags;                          // 0x14
};    // 0x18 bytes
typedef struct RpLightChunkInfo _rpLight;
typedef enum RpLightType RpLightType;
typedef enum RpLightFlag RpLightFlag;
typedef enum rpLightPrivateFlag rpLightPrivateFlag;
typedef struct RpLight RpLight;
struct RpLight {
    RwObjectHasFrame object;                        // 0x0
    RwReal radius;                                  // 0x14
    RwRGBAReal color;                               // 0x18
    RwReal minusCosAngle;                           // 0x28
    RwLinkList WorldSectorsInLight;                 // 0x2C
    RwLLLink inWorld;                               // 0x34
    RwUInt16 lightFrame;                            // 0x3C
};    // 0x40 bytes
typedef RpLight *(*RpLightCallBack)();
typedef struct RpLightTie RpLightTie;
struct RpLightTie {
    RwLLLink lightInWorldSector;                    // 0x0
    RpLight *light;                                 // 0x8
    RwLLLink WorldSectorInLight;                    // 0xC
    RpWorldSector *sect;                            // 0x14
};    // 0x18 bytes
typedef enum RpGeometryFlag RpGeometryFlag;
typedef enum RpGeometryLockMode RpGeometryLockMode;
typedef enum _rpGeometryInstanceFlags rpGeometryInstanceFlags;
typedef struct rpGeometryGlobals rpGeometryGlobals;
struct rpGeometryGlobals {
    RwFreeList *geomFreeList;                       // 0x0
};    // 0x4 bytes
typedef struct RpGeometry RpGeometry;
typedef struct RpMorphTarget RpMorphTarget;
typedef struct RpTriangle RpTriangle;
struct RpGeometry {
    RwObject object;                                // 0x0
    RwResEntry *repEntry;                           // 0x8
    RwUInt16 lockedSinceLastInst;                   // 0xC
    RwInt16 refCount;                               // 0xE
    RpMaterialList matList;                         // 0x10
    RwInt32 numTriangles;                           // 0x1C
    RwInt32 numVertices;                            // 0x20
    RwInt32 numMorphTargets;                        // 0x24
    RpTriangle *triangles;                          // 0x28
    RwRGBA *preLitLum;                              // 0x2C
    RwTexCoords *vertexTexCoords;                   // 0x30
    RwSurfaceProperties ignoredSurfaceProps;        // 0x34
    RpMeshHeader *mesh;                             // 0x40
    RpMorphTarget *morphTarget;                     // 0x44
    rpGeometryInstanceFlags instanceFlags;          // 0x48
};    // 0x4C bytes
struct RpMorphTarget {
    RpGeometry *parentGeom;                         // 0x0
    RwSphere boundingSphere;                        // 0x4
    RwV3d *verts;                                   // 0x14
    RwV3d *normals;                                 // 0x18
};    // 0x1C bytes
struct RpTriangle {
    RwUInt16 vertIndex[3];                          // 0x0
    RwInt16 matIndex;                               // 0x6
};    // 0x8 bytes
typedef struct RpGeometryChunkInfo RpGeometryChunkInfo;
struct RpGeometryChunkInfo {
    RwInt32 flags;                                  // 0x0
    RwInt32 numTriangles;                           // 0x4
    RwInt32 numVertices;                            // 0x8
    RwInt32 numMorphTargets;                        // 0xC
    RwSurfaceProperties ignoredSurfaceProps;        // 0x10
};    // 0x1C bytes
typedef struct RpGeometryChunkInfo _rpGeometry;
typedef RpGeometry *(*RpGeometryCallBack)();
typedef void (*RpGeometrySortByMaterialCallBack)();
typedef enum RpInterpolatorFlag rpInterpolatorFlag;
typedef enum RpAtomicFlag RpAtomicFlag;
typedef enum RpAtomicSetGeomFlag RpAtomicSetGeomFlag;
typedef enum RpAtomicPrivateFlag rpAtomicPrivateFlag;
typedef struct RpAtomic RpAtomic;
typedef RpAtomic *(*RpAtomicCallBackRender)();
typedef struct RpClump RpClump;
typedef struct RpInterpolator RpInterpolator;
struct RpInterpolator {
    RwInt32 flags;                                  // 0x0
    RwInt16 startMorphTarget;                       // 0x4
    RwInt16 endMorphTarget;                         // 0x6
    RwReal time;                                    // 0x8
    RwReal recipTime;                               // 0xC
    RwReal position;                                // 0x10
};    // 0x14 bytes
struct RpAtomic {
    RwObjectHasFrame object;                        // 0x0
    RwResEntry *repEntry;                           // 0x14
    RpGeometry *geometry;                           // 0x18
    RwSphere boundingSphere;                        // 0x1C
    RwSphere worldBoundingSphere;                   // 0x2C
    RpClump *clump;                                 // 0x3C
    RwLLLink inClumpLink;                           // 0x40
    RpAtomicCallBackRender renderCallBack;          // 0x48
    RpInterpolator interpolator;                    // 0x4C
    RwUInt16 renderFrame;                           // 0x60
    RwUInt16 collisionFrame;                        // 0x62
    RwLinkList llWorldSectorsInAtomic;              // 0x64
    RxPipeline *pipeline;                           // 0x6C
};    // 0x70 bytes
typedef RpClump *(*RpClumpCallBack)();
struct RpClump {
    RwObject object;                                // 0x0
    RwLinkList atomicList;                          // 0x8
    RwLLLink inWorldLink;                           // 0x10
    RpClumpCallBack callback;                       // 0x18
    RwUInt16 renderFrame;                           // 0x1C
};    // 0x20 bytes
typedef RpAtomic *(*RpAtomicCallBack)();
typedef struct RpTie RpTie;
struct RpTie {
    RwLLLink lAtomicInWorldSector;                  // 0x0
    RpAtomic *apAtom;                               // 0x8
    RwLLLink lWorldSectorInAtomic;                  // 0xC
    RpWorldSector *worldSector;                     // 0x14
};    // 0x18 bytes
typedef struct RpClumpChunkInfo RpClumpChunkInfo;
struct RpClumpChunkInfo {
    RwInt32 numAtomics;                             // 0x0
};    // 0x4 bytes
typedef struct RpClumpChunkInfo _rpClump;
typedef enum RpWorldPrivateFlag RpWorldPrivateFlag;
typedef enum RpWorldFlag RpWorldFlag;
typedef enum RpWorldRenderOrder RpWorldRenderOrder;
typedef RpWorldSector *(*RpWorldSectorCallBackRender)();
typedef struct RpWorld RpWorld;
struct RpWorld {
    RwObject object;                                // 0x0
    RpWorldRenderOrder renderOrder;                 // 0x8
    RpMaterialList matList;                         // 0xC
    RpSector *rootSector;                           // 0x18
    RwInt32 numClumpsInWorld;                       // 0x1C
    RwLLLink *currentClumpLink;                     // 0x20
    RwLinkList clumpList;                           // 0x24
    RwLinkList lightList;                           // 0x2C
    RwLinkList directionalLightList;                // 0x34
    RwV3d worldOrigin;                              // 0x3C
    RwBBox boundingBox;                             // 0x48
    RwSurfaceProperties surfaceProps;               // 0x60
    RpWorldSectorCallBackRender renderCallBack;     // 0x6C
    RxPipeline *pipeline;                           // 0x70
};    // 0x74 bytes
typedef RpLight *RxLight;
typedef enum RxPS2ObjectType RxPS2ObjectType;
typedef union RxObjUnion RxObjUnion;
union RxObjUnion {
    RpWorldSector *worldSector;
    RpAtomic *atomic;
    void *agnostic;
};    // 0x4 bytes
typedef struct RxPS2DMASessionRecord RxPS2DMASessionRecord;
struct RxPS2DMASessionRecord {
    RxPS2ObjectType objType;                        // 0x0
    RxObjUnion sourceObject;                        // 0x4
    RwFrustumTestResult inFrustum;                  // 0x8
    RwUInt16 serialNum;                             // 0xC
    RwUInt8 transType;                              // 0xE
    RwUInt8 primType;                               // 0xF
};    // 0x10 bytes
typedef struct RxPS2Mesh RxPS2Mesh;
struct RxPS2Mesh {
    RpMesh *mesh;                                   // 0x0
    RwResEntry **cacheEntryRef;                     // 0x4
};    // 0x8 bytes
typedef struct RpWorldChunkInfoSector RpWorldSectorChunkInfo;
struct RpWorldChunkInfoSector {
    RwInt32 matListWindowBase;                      // 0x0
    RwInt32 numPolygons;                            // 0x4
    RwInt32 numVertices;                            // 0x8
    RwV3d inf;                                      // 0xC
    RwV3d sup;                                      // 0x18
    RwBool collSectorPresent;                       // 0x24
    RwBool unused;                                  // 0x28
};    // 0x2C bytes
typedef struct RpWorldChunkInfoSector _rpWorldSector;
typedef struct RpPlaneSectorChunkInfo RpPlaneSectorChunkInfo;
struct RpPlaneSectorChunkInfo {
    RwInt32 type;                                   // 0x0
    RwReal value;                                   // 0x4
    RwBool leftIsWorldSector;                       // 0x8
    RwBool rightIsWorldSector;                      // 0xC
    RwReal leftValue;                               // 0x10
    RwReal rightValue;                              // 0x14
};    // 0x18 bytes
typedef struct RpPlaneSectorChunkInfo _rpPlaneSector;
typedef struct RpWorldChunkInfo RpWorldChunkInfo;
struct RpWorldChunkInfo {
    RwBool rootIsWorldSector;                       // 0x0
    RwV3d invWorldOrigin;                           // 0x4
    RwSurfaceProperties surfaceProps;               // 0x10
    RwInt32 numPolygons;                            // 0x1C
    RwInt32 numVertices;                            // 0x20
    RwInt32 numPlaneSectors;                        // 0x24
    RwInt32 numWorldSectors;                        // 0x28
    RwInt32 colSectorSize;                          // 0x2C
    RwInt32 flags;                                  // 0x30
};    // 0x34 bytes
typedef struct RpWorldChunkInfo _rpWorld;
typedef struct RtQuat RtQuat;
struct RtQuat {
    RwV3d imag;                                     // 0x0
    RwReal real;                                    // 0xC
};    // 0x10 bytes
typedef RtQuat RpQuat;
typedef struct RtSlerp RtSlerp;
struct RtSlerp {
    RwInt32 matRefMask;                             // 0x0
    RwMatrix *startMat;                             // 0x4
    RwMatrix *endMat;                               // 0x8
    RwV3d axis;                                     // 0xC
    RwReal angle;                                   // 0x18
    RwBool useLerp;                                 // 0x1C
};    // 0x20 bytes
typedef struct RtQuatSlerpCache RtQuatSlerpCache;
struct RtQuatSlerpCache {
    RtQuat raFrom;                                  // 0x0
    RtQuat raTo;                                    // 0x10
    RwReal omega;                                   // 0x20
    RwBool nearlyZeroOm;                            // 0x24
};    // 0x28 bytes
typedef struct RtQuatSlerpArgandCache RtQuatSlerpArgandCache;
struct RtQuatSlerpArgandCache {
    RtQuat logTo;                                   // 0x0
    RtQuat logBase;                                 // 0x10
};    // 0x20 bytes
typedef RtQuatSlerpCache RtQSlerpCache;
typedef struct rpAnimGlobals rpAnimGlobals;
struct rpAnimGlobals {
    RwFreeList *animListFreeList;                   // 0x0
};    // 0x4 bytes
typedef RtQuat RpRotateKey;
typedef RwV3d RpTranslateKey;
typedef struct rpAnimInterpolator rpAnimInterpolator;
struct rpAnimInterpolator {
    RwInt32 startKeyFrame;                          // 0x0
    RwInt32 endKeyFrame;                            // 0x4
    RwReal time;                                    // 0x8
};    // 0xC bytes
typedef enum RpAnimType RpAnimType;
typedef struct rpAnimTransformState rpAnimTransformState;
struct rpAnimTransformState {
    RwUInt32 flags;                                 // 0x0
    RtQSlerpCache quatSlerpCache;                   // 0x4
};    // 0x2C bytes
typedef struct RpAnimSequence RpAnimSequence;
struct RpAnimSequence {
    RwInt32 refCnt;                                 // 0x0
    RwChar *name;                                   // 0x4
    RpAnimType type;                                // 0x8
    RwInt32 numKeys;                                // 0xC
    void *keys;                                     // 0x10
    RwInt32 numInterpolators;                       // 0x14
    rpAnimInterpolator *interps;                    // 0x18
};    // 0x1C bytes
typedef struct rpAnimSequenceList rpAnimSequenceList;
struct rpAnimSequenceList {
    RpAnimSequence *sequence;                       // 0x0
    rpAnimSequenceList *next;                       // 0x4
};    // 0x8 bytes
typedef struct rpAnimState rpAnimState;
struct rpAnimState {
    RpAnimSequence *sequence;                       // 0x0
    rpAnimInterpolator *currentInterp;              // 0x4
    RwReal position;                                // 0x8
};    // 0xC bytes
typedef enum rpStateFlags rpStateFlags;
typedef struct rpAnimFrame rpAnimFrame;
struct rpAnimFrame {
    RwInt32 numTranslateSequences;                  // 0x0
    rpAnimSequenceList *translateSequences;         // 0x4
    RwInt32 numRotateSequences;                     // 0x8
    rpAnimSequenceList *rotateSequences;            // 0xC
};    // 0x10 bytes
typedef struct rpAnimFrameState rpAnimFrameState;
struct rpAnimFrameState {
    rpAnimTransformState transformState;            // 0x0
    rpAnimState *translateState;                    // 0x2C
    rpAnimState *rotateState;                       // 0x30
};    // 0x34 bytes
typedef struct rpAnimFrameList rpAnimFrameList;
struct rpAnimFrameList {
    RwFrame *frame;                                 // 0x0
    rpAnimFrameState animFrameState;                // 0x4
    rpAnimFrameList *next;                          // 0x38
};    // 0x3C bytes
typedef struct RpAnimClumpSequence RpAnimClumpSequence;
typedef RpClump *(*RpAnimClumpSequenceCallBack)();
struct RpAnimClumpSequence {
    RwChar *name;                                   // 0x0
    RwReal duration;                                // 0x4
    RwReal position;                                // 0x8
    RwBool forward;                                 // 0xC
    RwInt32 priority;                               // 0x10
    rpAnimFrameList *frameList;                     // 0x14
    RpAnimClumpSequenceCallBack fpAnimClumpSeqCB;   // 0x18
    void *callBackData;                             // 0x1C
    RpAnimClumpSequence *next;                      // 0x20
};    // 0x24 bytes
typedef struct rpAnimClump rpAnimClump;
struct rpAnimClump {
    RwInt32 numAnimClumpSequences;                  // 0x0
    rwFrameList frameList;                          // 0x4
    RpAnimClumpSequence *clumpSequenceList;         // 0xC
    RpAnimClumpSequence *activeClumpSequenceList;   // 0x10
};    // 0x14 bytes
typedef RpAnimClumpSequence *(*RpAnimClumpForAllSequencesCallBack)();
typedef RpAnimSequence *(*RpAnimFrameForAllSequencesCallBack)();
typedef struct RpAnimDatabaseEntry RpAnimDatabaseEntry;
struct RpAnimDatabaseEntry {
    RwChar *name;                                   // 0x0
    RwInt32 numAnimSequences;                       // 0x4
    RwInt32 *tagArray;                              // 0x8
    RpAnimSequence **animSequences;                 // 0xC
    RpAnimDatabaseEntry *next;                      // 0x10
};    // 0x14 bytes
typedef struct RpAnimDatabase RpAnimDatabase;
struct RpAnimDatabase {
    RwInt32 numEntries;                             // 0x0
    RpAnimDatabaseEntry *entries;                   // 0x4
};    // 0x8 bytes
typedef struct RpMorphInterpolator RpMorphInterpolator;
struct RpMorphInterpolator {
    RwInt32 flags;                                  // 0x0
    RwInt16 startMorphTarget;                       // 0x4
    RwInt16 endMorphTarget;                         // 0x6
    RwReal time;                                    // 0x8
    RwReal recipTime;                               // 0xC
    RpMorphInterpolator *next;                      // 0x10
};    // 0x14 bytes
typedef RwReal (*RpMorphGeometryCallBack)();
typedef struct RtCharsetDesc RtCharsetDesc;
struct RtCharsetDesc {
    RwInt32 width;                                  // 0x0
    RwInt32 height;                                 // 0x4
    RwInt32 count;                                  // 0x8
    RwInt32 tilewidth;                              // 0xC
    RwInt32 tileheight;                             // 0x10
};    // 0x14 bytes
typedef RwRaster RtCharset;
typedef struct RpSkinVector RpSkinVector;
struct RpSkinVector {
    RwReal x;                                       // 0x0
    RwReal y;                                       // 0x4
    RwReal z;                                       // 0x8
    RwReal w;                                       // 0xC
};    // 0x10 bytes
typedef struct RpSkinFrame RpSkinFrame;
struct RpSkinFrame {
    RtQuat q;                                       // 0x0
    RwV3d t;                                        // 0x10
    RwReal time;                                    // 0x1C
    RpSkinFrame *prevFrame;                         // 0x20
};    // 0x24 bytes
typedef struct RpSkinBoneInfo RpSkinBoneInfo;
struct RpSkinBoneInfo {
    RwInt32 boneTag;                                // 0x0
    RwInt32 boneIndex;                              // 0x4
    RwInt32 flags;                                  // 0x8
    RwUInt32 pad;                                   // 0xC
    RwMatrix boneToSkinMat;                         // 0x10
    RwFrame *pFrame;                                // 0x50
    RwUInt32 pad2[3];                               // 0x54
};    // 0x60 bytes
typedef struct RpSkinAnim RpSkinAnim;
struct RpSkinAnim {
    RwInt32 numFrames;                              // 0x0
    RwInt32 flags;                                  // 0x4
    RwReal duration;                                // 0x8
    RpSkinFrame *pFrames;                           // 0xC
};    // 0x10 bytes
typedef struct RpSkinSkeleton RpSkinSkeleton;
typedef RpSkinSkeleton *(*RpSkinSkeletonCallBack)();
struct RpSkinSkeleton {
    RwInt32 numBones;                               // 0x0
    RpSkinAnim *pCurrentAnim;                       // 0x4
    RwReal currentTime;                             // 0x8
    RpSkinFrame *pNextFrame;                        // 0xC
    RpSkinSkeletonCallBack pAnimCallBack;           // 0x10
    void *pAnimCallBackData;                        // 0x14
    RwReal animCallBackTime;                        // 0x18
    RpSkinSkeletonCallBack pAnimLoopCallBack;       // 0x1C
    void *pAnimLoopCallBackData;                    // 0x20
    RwMatrix *pMatrixArray;                         // 0x24
    void *pMatrixArrayUnaligned;                    // 0x28
};    // 0x2C bytes
typedef struct RwMatrixWeights RwMatrixWeights;
struct RwMatrixWeights {
    RwReal w0;                                      // 0x0
    RwReal w1;                                      // 0x4
    RwReal w2;                                      // 0x8
    RwReal w3;                                      // 0xC
};    // 0x10 bytes
typedef struct RpSkin RpSkin;
struct RpSkin {
    RwInt32 numBones;                               // 0x0
    RpSkinBoneInfo *pBoneInfo;                      // 0x4
    RwInt32 totalVertices;                          // 0x8
    RpGeometry *pGeometry;                          // 0xC
    RpSkinSkeleton *pCurrentSkeleton;               // 0x10
    RwUInt32 *pMatrixIndexMap;                      // 0x14
    RwMatrixWeights *pMatrixWeightsMap;             // 0x18
    void *pPlatformData;                            // 0x1C
};    // 0x20 bytes

RwBool RwEngineInit(RwMemoryFunctions *memFuncs, RwUInt32 initFlags);
RwBool RwEngineOpen(RwEngineOpenParams *initParams);
RwBool RwEngineStart(void);
RwBool RwEngineStop(void);
RwBool RwEngineClose(void);
RwBool RwEngineTerm(void);
RwBool RwEngineSetVideoMode(RwInt32 modeIndex);
RwFileFunctions *RwOsGetFileInterface(void);
RwMemoryFunctions *RwOsGetMemoryInterface(void);
RwBool RwResourcesEmptyArena(void);
RwInt32 RwResourcesGetArenaUsage(void);
RwBool RwResourcesSetArenaSize(RwUInt32 size);
RwBool RwRenderStateSet(RwRenderState state, void *value);
RwBool RwIm2DRenderPrimitive(RwPrimitiveType primType, RwIm2DVertex *vertices, RwInt32 numVertices);
/* Pool accessor inferred from the immediate mode entry points. */
rwIm3DPool *RwIm3DGetPool(void);
void *RwIm3DTransform(RwIm3DVertex *pVerts, RwUInt32 numVerts, RwMatrix *ltm, RwUInt32 flags);
RwBool RwIm3DRenderPrimitive(RwPrimitiveType primType);
RwBool RwIm3DEnd(void);
RwStream *RwStreamOpen(RwStreamType type, RwStreamAccessType accessType, const void *pData);
RwBool RwStreamClose(RwStream *stream, void *pData);
RwBool RwStreamFindChunk(RwStream *stream, RwUInt32 type, RwUInt32 *lengthOut, RwUInt32 *versionOut);
RwV3d *RwV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix);
RwV3d *RwV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix);
RwMatrix *RwMatrixUpdate(RwMatrix *matrix);
RwMatrix *RwMatrixMultiply(RwMatrix *matrixOut, const RwMatrix *matrixIn1, const RwMatrix *matrixIn2);
RwMatrix *RwMatrixInvert(RwMatrix *matrixOut, const RwMatrix *matrixIn);
RwMatrix *RwMatrixRotate(RwMatrix *matrix, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
RwMatrix *RwMatrixScale(RwMatrix *matrix, const RwV3d *scale, RwOpCombineType combineOp);
RwMatrix *RwMatrixTranslate(RwMatrix *matrix, const RwV3d *translation, RwOpCombineType combineOp);
RwMatrix *RwMatrixTransform(RwMatrix *matrix, const RwMatrix *transform, RwOpCombineType combineOp);
RwFrame *RwFrameCreate(void);
RwBool RwFrameDestroy(RwFrame *frame);
RwMatrix *RwFrameGetMatrix(RwFrame *frame);
RwMatrix *RwFrameGetLTM(RwFrame *frame);
RwFrame *RwFrameUpdateObjects(RwFrame *frame);
RwFrame *RwFrameSetIdentity(RwFrame *frame);
RwFrame *RwFrameTransform(RwFrame *frame, const RwMatrix *m, RwOpCombineType combine);
RwFrame *RwFrameTranslate(RwFrame *frame, const RwV3d *v, RwOpCombineType combine);
RwCamera *RwCameraCreate(void);
RwBool RwCameraDestroy(RwCamera *camera);
RwCamera *RwCameraBeginUpdate(RwCamera *camera);
RwCamera *RwCameraEndUpdate(RwCamera *camera);
RwCamera *RwCameraClear(RwCamera *camera, RwRGBA *colour, RwInt32 clearMode);
RwCamera *RwCameraShowRaster(RwCamera *camera, void *pDev, RwUInt32 flags);
RwCamera *RwCameraGetCurrentCamera(void);
RwFrame *RwCameraGetFrame(const RwCamera *camera);
RwCamera *RwCameraSetFrame(RwCamera *camera, RwFrame *frame);
RwRaster *RwCameraGetRaster(const RwCamera *camera);
RwCamera *RwCameraSetRaster(RwCamera *camera, RwRaster *raster);
RwRaster *RwCameraGetZRaster(const RwCamera *camera);
RwCamera *RwCameraSetZRaster(RwCamera *camera, RwRaster *zRaster);
const RwV2d *RwCameraGetViewWindow(const RwCamera *camera);
RwCamera *RwCameraSetViewWindow(RwCamera *camera, const RwV2d *viewWindow);
RwCamera *RwCameraSetNearClipPlane(RwCamera *camera, RwReal nearClip);
RwCamera *RwCameraSetFarClipPlane(RwCamera *camera, RwReal farClip);
RwCamera *RwCameraSetFogDistance(RwCamera *camera, RwReal fogDistance);
RwFrustumTestResult RwCameraFrustumTestSphere(const RwCamera *camera, const RwSphere *sphere);
RpWorld *RwCameraGetWorld(const RwCamera *camera);
RwRaster *RwRasterCreate(RwInt32 width, RwInt32 height, RwInt32 depth, RwInt32 flags);
RwBool RwRasterDestroy(RwRaster *raster);
RwInt32 RwRasterGetWidth(const RwRaster *raster);
RwInt32 RwRasterGetHeight(const RwRaster *raster);
RwInt32 RwRasterGetDepth(const RwRaster *raster);
RwInt32 RwRasterGetStride(const RwRaster *raster);
RwUInt8 *RwRasterLock(RwRaster *raster, RwUInt8 level, RwInt32 lockMode);
RwRaster *RwRasterUnlock(RwRaster *raster);
RwUInt8 *RwRasterLockPalette(RwRaster *raster, RwInt32 lockMode);
RwRaster *RwRasterUnlockPalette(RwRaster *raster);
RwBool RwRasterClear(RwInt32 pixelValue);
RwRaster *RwRasterPushContext(RwRaster *raster);
RwRaster *RwRasterPopContext(void);
RwRaster *RwRasterRenderScaled(RwRaster *raster, RwRect *rect);
RwRaster *RwRasterSubRaster(RwRaster *subRaster, RwRaster *raster, RwRect *rect);
RwRaster *RwRasterSetFromImage(RwRaster *raster, RwImage *image);
RwImage *RwImageRead(const RwChar *imageName);
RwImage *RwImageReadMaskedImage(const RwChar *imageName, const RwChar *maskname);
RwBool RwImageDestroy(RwImage *image);
RwInt32 RwImageGetWidth(const RwImage *image);
RwInt32 RwImageGetHeight(const RwImage *image);
RwInt32 RwImageGetDepth(const RwImage *image);
const RwChar *RwImageSetPath(const RwChar *path);
RwImage *RwImageFindRasterFormat(RwImage *ipImage, RwInt32 nRasterType, RwInt32 *npWidth, RwInt32 *npHeight, RwInt32 *npDepth, RwInt32 *npFormat);
RwImage *RwImageReadPNG(const RwChar *imageName);
RwImage *RwImageReadBMP(const RwChar *imageName);
RwBool RwImageRegisterImageFormat(const RwChar *extension, RwImageCallBackRead imageRead, RwImageCallBackWrite imageWrite);
RwTexture *RwTextureCreate(RwRaster *raster);
RwBool RwTextureDestroy(RwTexture *texture);
RwTexture *RwTextureRead(const RwChar *name, const RwChar *maskName);
RwChar *RwTextureGetName(RwTexture *texture);
RwTexture *RwTextureSetName(RwTexture *texture, const RwChar *name);
RwTexture *RwTextureSetMaskName(RwTexture *texture, const RwChar *maskName);
RwTexture *RwTextureSetFilterMode(RwTexture *texture, RwTextureFilterMode filtering);
RwTexDictionary *RwTexDictionaryCreate(void);
RwBool RwTexDictionaryDestroy(RwTexDictionary *dict);
RwTexture *RwTexDictionaryAddTexture(RwTexDictionary *dict, RwTexture *texture);
RwTexture *RwTexDictionaryRemoveTexture(RwTexture *texture);
RwTexture *RwTexDictionaryFindNamedTexture(RwTexDictionary *dict, const RwChar *name);
RwTexDictionary *RwTexDictionaryGetCurrent(void);
RwTexDictionary *RwTexDictionarySetCurrent(RwTexDictionary *dict);
RwBool RpSkyTextureSetMipmapK(RwTexture *texture, RwReal K);
RwBool RpSkyTextureSetMipmapL(RwTexture *texture, RwInt32 L);
RpWorld *RpWorldCreate(RwBBox *boundingBox);
RwBool RpWorldPluginAttach(void);
const RwV3d *RpWorldGetOrigin(const RpWorld *world);
RpWorld *RpWorldAddCamera(RpWorld *world, RwCamera *camera);
RpWorld *RpWorldAddLight(RpWorld *world, RpLight *light);
RpWorld *RpWorldRemoveLight(RpWorld *world, RpLight *light);
RpWorld *RpWorldForAllWorldSectors(RpWorld *world, RpWorldSectorCallBack fpCallBack, void *pData);
RpWorld *RpWorldSectorGetWorld(const RpWorldSector *sector);
RpClump *RpClumpStreamRead(RwStream *stream);
RwBool RpClumpDestroy(RpClump *clump);
RpClump *RpClumpRender(RpClump *clump);
RpClump *RpClumpForAllAtomics(RpClump *clump, RpAtomicCallBack callback, void *pData);
RpAtomic *RpAtomicSetFrame(RpAtomic *atomic, RwFrame *frame);
const RpGeometry *RpGeometryForAllMaterials(const RpGeometry *geometry, RpMaterialCallBack fpCallBack, void *pData);
RpGeometry *_rpGeometrySetSurfaceProperties(RpGeometry *geometry, const RwSurfaceProperties *surfProps);
const RwSurfaceProperties *_rpGeometryGetSurfaceProperties(const RpGeometry *geometry);
RpLight *RpLightCreate(RwInt32 type);
RwBool RpLightDestroy(RpLight *light);
RpLight *RpLightSetColor(RpLight *light, const RwRGBAReal *color);
RpLight *RpLightSetFlags(RpLight *light, RwUInt32 flags);
RpLight *RpLightSetFrame(RpLight *light, RwFrame *frame);
RpWorld *RpLightGetWorld(const RpLight *light);
RwBool RpSkinPluginAttach(void);
RwBool RpSkinInitPipeline(void);
RpSkin *RpSkinAtomicGetSkin(RpAtomic *atomic);
RwBool RpSkinSetSkeleton(RpSkin *skin, RpSkinSkeleton *skeleton);
RpSkinSkeleton *RpSkinGetSkeleton(RpSkin *skin);
RpSkinSkeleton *RpSkinSkeletonCreate(RpSkin *skin);
RpSkinSkeleton *RpSkinSkeletonDestroy(RpSkin *skin);
RwBool RpSkeletonDestroy(RpSkinSkeleton *skeleton);
RwBool RpSkinSkeletonSetCurrentAnim(RpSkinSkeleton *skeleton, RpSkinAnim *anim);
RwBool RpSkinSetCurrentAnim(RpSkin *skin, RpSkinAnim *anim);
RwBool RpSkinSkeletonSetCurrentAnimTime(RpSkinSkeleton *skeleton, RwReal time);
RwBool RpSkinSkeletonAddAnimTime(RpSkinSkeleton *skeleton, RwReal time);
RwBool RpSkinSkeletonSubAnimTime(RpSkinSkeleton *skeleton, RwReal time);
RwBool RpSkinAddAnimTime(RpSkin *skin, RwReal time);
RwBool RpSkinSubAnimTime(RpSkin *skin, RwReal time);
RwBool RpSkinSkeletonBlend(RpSkinSkeleton *out, RpSkinSkeleton *in1, RpSkinSkeleton *in2, RwReal alpha);
void RpSkinFrameBlend(RpSkinFrame *out, RpSkinFrame *in1, RpSkinFrame *in2, RwReal alpha);
RwBool RpSkinUpdateMatrices(RpSkin *skin);
RwBool RpSkinAttachFrameToBone(RpSkin *skin, RwInt32 boneIndex, RwFrame *frame);
RwInt32 RpSkinBoneTagToBoneIndex(RpSkin *skin, RwInt32 tag);
RpSkinAnim *RpSkinAnimRead(const RwChar *filename);
RwBool RpSkinAnimDestroy(RpSkinAnim *anim);
RtQuat *RtQuatRotate(RtQuat *quat, const RwV3d *axis, RwReal angle, RwOpCombineType combineOp);
RtCharset *RtCharsetCreate(const RwRGBA *foreGround, const RwRGBA *backGround);
RwBool RtCharsetDestroy(RtCharset *charSet);
RtCharset *RtCharsetSetColors(RtCharset *charSet, const RwRGBA *foreGround, const RwRGBA *backGround);

#endif
