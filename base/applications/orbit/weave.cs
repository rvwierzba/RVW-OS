/*
 * PROJECT:     RVW OS file manager
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Call the hooks of places.cs and warm.cs from the methods of Orbit
 * COPYRIGHT:   Copyright 2026 RVW OS
 */

using System;
using System.Linq;
using Mono.Cecil;
using Mono.Cecil.Cil;
using Mono.Cecil.Rocks;

static class Weave
{
    static ModuleDefinition orbit;
    static TypeDefinition hooks, warm;

    static MethodReference Hook(string name, params string[] types) =>
        orbit.Import(hooks.Methods.Single(m => m.Name == name && (types.Length == 0 || m.Parameters.Select(p => p.ParameterType.Name).SequenceEqual(types))));

    static MethodReference WarmHook(string name) => orbit.Import(warm.Methods.Single(m => m.Name == name));

    static MethodDefinition Method(string type, string name, int parameters) =>
        orbit.GetType(type).Methods.Single(m => m.Name == name && m.Parameters.Count == parameters);

    /* The hook gets what the method got; when it returns true the method returns its result */
    static void Before(MethodDefinition method, MethodReference hook, FieldReference field = null)
    {
        ILProcessor code = method.Body.GetILProcessor();
        Instruction first = method.Body.Instructions[0];
        bool result = method.ReturnType.MetadataType != MetadataType.Void;
        VariableDefinition value = null;

        void Add(Instruction instruction) => code.InsertBefore(first, instruction);
        if (field != null)
        {
            Add(code.Create(OpCodes.Ldarg_0));
            Add(code.Create(OpCodes.Ldfld, field));
        }
        else
        {
            if (method.HasThis)
                Add(code.Create(OpCodes.Ldarg_0));
            foreach (ParameterDefinition parameter in method.Parameters)
                Add(code.Create(OpCodes.Ldarg, parameter));
        }
        if (result)
        {
            value = new VariableDefinition(method.ReturnType);
            method.Body.Variables.Add(value);
            method.Body.InitLocals = true;
            Add(code.Create(OpCodes.Ldloca, value));
        }
        Add(code.Create(OpCodes.Call, hook));
        Add(code.Create(OpCodes.Brfalse, first));
        if (result)
            Add(code.Create(OpCodes.Ldloc, value));
        Add(code.Create(OpCodes.Ret));
    }

    static void After(MethodDefinition method, MethodReference hook)
    {
        method.Body.SimplifyMacros();
        ILProcessor code = method.Body.GetILProcessor();
        Instruction call = code.Create(OpCodes.Ldarg_0);

        foreach (Instruction leave in method.Body.Instructions.Where(i => i.OpCode == OpCodes.Ret).ToArray())
        {
            leave.OpCode = OpCodes.Br;
            leave.Operand = call;
        }
        code.Append(call);
        foreach (ParameterDefinition parameter in method.Parameters.Where((_, i) => i < hook.Parameters.Count - 1))
            code.Append(code.Create(OpCodes.Ldarg, parameter));
        code.Append(code.Create(OpCodes.Call, hook));
        code.Append(code.Create(OpCodes.Ret));
        method.Body.OptimizeMacros();
    }

    static void Main(string[] args)
    {
        const string Window = "Orbit.MainWindow";

        orbit = ModuleDefinition.ReadModule(args[0]);
        warm = ModuleDefinition.ReadModule(args[1]).GetType("Rvw.Warm");
        hooks = ModuleDefinition.ReadModule(args[1]).GetType("Rvw.SystemPlaces");

        Before(Method(Window, "IsTag", 1), Hook("Tag"));
        Before(Method(Window, "Display", 1), Hook("Display"));
        Before(Method(Window, "ParentOf", 1), Hook("Parent"));
        Before(Method(Window, "Enumerate", 1), Hook("List"));
        Before(Method("Orbit.Native", "GetShellImage", 3), Hook("Picture"));
        Before(Method("Orbit.IconService", "UsePack", 2), Hook("Pack"));

        /* The part of LoadCurrent that reads the folder in the background */
        MethodDefinition load = orbit.GetType(Window).NestedTypes.SelectMany(t => t.Methods).Single(m =>
            m.Name.StartsWith("<LoadCurrent>") && m.HasBody &&
            m.Body.Instructions.Any(i => i.Operand is MethodReference { Name: "FromPaths" }));
        Before(load, Hook("List"), load.DeclaringType.Fields.Single(f => f.Name == "path"));

        Before(Method(Window, "OpenItems", 2), Hook("OpenItems"));
        Before(Method(Window, "ShowItemMenu", 2), Hook("Menu"));
        Before(Method(Window, "SideItem_RightClick", 2), Hook("SideMenu"));
        Before(Method(Window, "ShowProperties", 0), Hook("Properties"));
        foreach (string name in new[] { "BeginRenameSelected", "ShareSelected", "TogglePreview" })
            Before(Method(Window, name, 0), Hook("Block", "Window"));
        foreach (string name in new[] { "CopyToClipboard", "DeleteSelected" })
            Before(Method(Window, name, 1), Hook("Block", "Window", "Boolean"));
        Before(Method(Window, "StartFileDrag", 2), Hook("Block", "Window", "ListBox", "String[]"));

        Before(Method(Window, "DropTargetFor", 3), Hook("Drop"));

        After(Method(Window, "BuildPlaces", 0), Hook("Sidebar"));
        After(Method(Window, "UpdateChrome", 0), Hook("Chrome"));
        After(Method(Window, "UpdateCommandBar", 0), Hook("Commands"));
        After(Method(Window, "UpdateStatus", 0), Hook("Status"));

        Before(Method(Window, "get_AnimationsOn", 0), WarmHook("Still"));
        Before(Method(Window, "CaptureState", 0), WarmHook("Capture"));
        Before(Method(Window, "OpenFind", 0), WarmHook("SearchNow"));
        Before(Method("Orbit.SearchService", "Start", 0), WarmHook("Search"));
        After(Method(Window, "RestorePlacement", 0), WarmHook("Place"));
        After(Method(Window, "OnClosing", 2), WarmHook("Closing"));

        orbit.Write(args[2]);
    }
}
