#include <stdio.h>
#include <string.h>
#include <XPLMUtilities.h>
#include <XPLMMenus.h>
#include <XPLMProcessing.h>
#include "BetaflightLink.h"
#include "XPlaneAdapter.h"
#include "XmlSetup.h"

static CBetaflightLink *betaFlightLink;
static CXPlaneAdapter *xplaneAdapter;
static XPLMFlightLoopID loopId;
static CXmlSetup *setupData;

PLUGIN_API int XPluginStart(char *        outName,
                            char *        outSig,
                            char *        outDesc)
{
    strcpy(outName, "BetaflightXPlanePlugin");
    strcpy(outSig, "SITL.Betaflight.XPlanePlugin");
    strcpy(outDesc, "Betaflight SITL <-> X-Plane plugin");
    return true;
}

PLUGIN_API void XPluginStop(void)
{
    betaFlightLink->Terminate();
    XPLMDestroyFlightLoop(loopId);

    if (betaFlightLink != NULL) {
        delete betaFlightLink;
        betaFlightLink = NULL;
    }
    if (xplaneAdapter != NULL) {
        delete xplaneAdapter;
        xplaneAdapter = NULL;
    }
    if (setupData != NULL) {
        delete setupData;
        setupData = NULL;
    }
}

PLUGIN_API void XPluginDisable(void)
{
}

static float floop_cb(float elapsed1, float elapsed2, int ctr, void* refcon)
{
    if (betaFlightLink == NULL || xplaneAdapter == NULL) {
        return 0.0f;
    }

    betaFlightLink->receiveMotorCommands();
    xplaneAdapter->Update(elapsed1);
    betaFlightLink->sendFlightState();

    return -1.0f;
}

static void InitFlightLoop(void)
{
    XPLMCreateFlightLoop_t params;
    params.structSize = sizeof(XPLMCreateFlightLoop_t);
    params.callbackFunc = &floop_cb;
    params.phase = xplm_FlightLoop_Phase_AfterFlightModel;
    params.refcon = NULL;
    loopId = XPLMCreateFlightLoop(&params);
    XPLMScheduleFlightLoop(loopId, -1, true);
}

static std::map<XPLMCommandRef, std::string> gCommands;
int CommandHandler(XPLMCommandRef inCommand, XPLMCommandPhase inPhase, void *inRefcon)
{
    if (inPhase != xplm_CommandBegin) {
        return 1;
    }

    if (gCommands.count(inCommand) > 0) {
        const char*  command = gCommands[inCommand].c_str();
        if (!strcmp(command, "RestartSITL")) {
            betaFlightLink->Restart();
        } else if (!strcmp(command, "ThrowPlane")) {
            xplaneAdapter->planeLaunch();
        } else {
            betaFlightLink->setMode(command);
        }
    }
    return 1;
}

static void buildMenu(const pugi::xml_node& node, XPLMMenuID parentMenu)
{
    for (pugi::xml_node child = node.first_child(); child; child = child.next_sibling()) {
        const std::string name = child.name();
        if (name == "Item") {
            const char* mode = child.attribute("mode").as_string("");
            const char* label = child.attribute("label").as_string("");
            const char* description = child.attribute("description").as_string(label);
            const char* commandPath = child.attribute("reference").as_string("");
            if (*mode && *label && *commandPath) {
                XPLMCommandRef cmd = XPLMCreateCommand(commandPath, description);
                XPLMRegisterCommandHandler(cmd, CommandHandler, 1, NULL);
                XPLMAppendMenuItemWithCommand(parentMenu, label, cmd);
                gCommands[cmd] = mode;
            }
        } else if (name == "Separator") {
            XPLMAppendMenuSeparator(parentMenu);
        } else if (name == "Submenu") {
            const char* subName = child.attribute("name").as_string("");
            if (!*subName) {
                continue;
            }

            int idx = XPLMAppendMenuItem(parentMenu, subName, NULL, 1);

            XPLMMenuID subMenu = XPLMCreateMenu(
                subName,
                parentMenu,
                idx,
                NULL,
                NULL
            );
            if (!subMenu) {
                continue;
            }

            buildMenu(child, subMenu);
        }
    }
}

static void CreateBetaflightMenu()
{
    pugi::xml_node menu = setupData->getMenu();
    const char *menuName = menu.attribute("name").as_string("Betaflight");
    int menu_container_idx = XPLMAppendMenuItem(XPLMFindPluginsMenu(), menuName, 0, 0);
    XPLMMenuID rootMenu = XPLMCreateMenu("SITL", XPLMFindPluginsMenu(), menu_container_idx, NULL, NULL);
    buildMenu(menu, rootMenu);
}

PLUGIN_API int XPluginEnable(void)
{
    setupData = new CXmlSetup;
    betaFlightLink = new CBetaflightLink(setupData);
    xplaneAdapter = new CXPlaneAdapter(betaFlightLink, setupData);

    betaFlightLink->Initialize();
    xplaneAdapter->Initialize();

    InitFlightLoop();
    CreateBetaflightMenu();

    return 1;
}

PLUGIN_API void XPluginReceiveMessage(
                    XPLMPluginID    inFromWho,
                    int                inMessage,
                    void *            inParam)
{

}
