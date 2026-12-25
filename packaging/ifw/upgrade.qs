// Shared, read-only discovery for the controller and the component's commit hook.
// dmPackageVersion is supplied by create.cmake, never by an installer argument.
function dmPath(path) {
    return installer.fromNativeSeparators(String(path || "")).replace(/\/+$/, "");
}
function dmSamePath(a,b) {
    a=dmPath(a); b=dmPath(b);
    return systemInfo.productType === "windows" ? a.toLowerCase() === b.toLowerCase() : a === b;
}
function dmCompare(installed, next) {
    if (!/^\d+\.\d+\.\d+$/.test(installed) || !/^\d+\.\d+\.\d+$/.test(next))
        throw new Error("无法确认日序版本，已阻止覆盖。");
    var a=installed.split("."), b=next.split(".");
    for (var i=0; i<3; ++i) {
        if (+a[i] > +b[i]) throw new Error("已安装 "+installed+"，不能使用 "+next+" 降级覆盖。");
        if (+a[i] < +b[i]) return "升级";
    }
    return "修复";
}

function dmInspect(mode, target, previous) {
    var path=dmPath(target), result, response, helper;
    if (!path) throw new Error("安装路径不能为空。");
    if (systemInfo.productType === "windows") {
        helper=installer.readFile(":/daymark/windows_installations.ps1","UTF-8");
        if (!helper) throw new Error("无法读取安装检查程序。");
        // Windows GUI installers do not reliably capture stdout. Use one report per
        // operation and fail closed if the worker did not write a valid response.
        function literal(text) { return "'"+String(text).replace(/'/g,"''")+"'"; }
        var temp=dmPath(installer.environmentVariable("TEMP"));
        if (!temp) throw new Error("无法取得临时目录。");
        var report=temp+"/daymark-ifw-"+new Date().getTime()+"-"+Math.random().toString(16).slice(2)+".log";
        var prelude="$report="+literal(report)+"; $request=@{mode="+literal(mode)
            +"; target="+literal(path)+"; next="+literal(dmPackageVersion)
            +"; version="+literal(previous ? previous.version : "")
            +"; identity="+literal(previous ? previous.identity : "")+"};\n";
        var ps=installer.environmentVariable("SystemRoot")+"/System32/WindowsPowerShell/v1.0/powershell.exe";
        var args=["-NoLogo","-NoProfile","-NonInteractive","-WindowStyle","Hidden","-Command",prelude+helper];
        var ok=mode==="replace" ? installer.performOperation("Execute",[ps].concat(args)) :
                Number(installer.execute(ps,args)[1])===0;
        if (!ok || !installer.fileExists(report)) throw new Error("安装检查未完成，未收到有效结果。");
        try { response=JSON.parse(installer.readFile(report,"UTF-8").trim()); }
        finally { installer.performOperation("Delete",[report]); }
        result=["",0];
    } else {
        helper=installer.readFile(":/daymark/unix_installations.sh","UTF-8");
        if (!helper) throw new Error("无法读取安装检查程序。");
        result=installer.execute("/bin/sh",["-c",helper.replace(/\r\n?/g,"\n"),"daymark",
            mode==="discover"?"probe":mode,path,previous ? previous.version : ""],"","UTF-8","UTF-8");
        var fields=String(result[0]).trim().split("|");
        response={state:fields[0], path:path, version:fields[1], message:fields[1]};
    }
    if (!response || response.state==="error" || result.length<2 || Number(result[1])!==0)
        throw new Error(response && response.message || "检查安装目录失败。");
    if (mode==="replace" ? response.state!=="replaced" :
            response.state!=="fresh" && response.state!=="installed")
        throw new Error("安装目录状态异常。");
    response.path=dmPath(response.path);
    if (mode!=="discover" && !dmSamePath(path,response.path)) throw new Error("安装位置发生改变。");
    if (response.state==="installed") response.action=dmCompare(response.version,dmPackageVersion);
    console.log("[Daymark] "+mode+" "+response.state+" "+(response.version||"")+" "+response.path);
    return response;
}
