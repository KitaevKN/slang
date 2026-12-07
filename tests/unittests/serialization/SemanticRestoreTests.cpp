// SPDX-FileCopyrightText: Michael Popoloski
// SPDX-License-Identifier: MIT
#include "../../../source/serialization/ClassPropertyCodec.h"
#include "../../../source/serialization/ClassTypeCodec.h"
#include "../../../source/serialization/CompilationRegistrationSnapshot.h"
#include "../../../source/serialization/CompilationUnitCodec.h"
#include "../../../source/serialization/DeferredMemberCodec.h"
#include "../../../source/serialization/DefinitionCodec.h"
#include "../../../source/serialization/DefinitionRegistrySnapshot.h"
#include "../../../source/serialization/FormalArgumentCodec.h"
#include "../../../source/serialization/ForwardingTypedefCodec.h"
#include "../../../source/serialization/ImportCodec.h"
#include "../../../source/serialization/MethodPrototypeCodec.h"
#include "../../../source/serialization/NetCodec.h"
#include "../../../source/serialization/NetTypeCodec.h"
#include "../../../source/serialization/PackageCodec.h"
#include "../../../source/serialization/ParameterSymbolCodec.h"
#include "../../../source/serialization/PortCodec.h"
#include "../../../source/serialization/RecordWriter.h"
#include "../../../source/serialization/ScopeSnapshot.h"
#include "../../../source/serialization/SemanticRestore.h"
#include "../../../source/serialization/StatementBlockCodec.h"
#include "../../../source/serialization/SubroutineCodec.h"
#include "../../../source/serialization/SyntaxTreeCodec.h"
#include "../../../source/serialization/TypeAliasCodec.h"
#include "../../../source/serialization/TypeParameterCodec.h"
#include "SlcuWireEnums.h"
#include "Test.h"

#include "slang/syntax/AllSyntax.h"

using namespace slang::serialization::detail;

TEST_CASE("Semantic dispatcher allocates identities before fixing cyclic class and method edges",
          "[slcu]") {
    const BuiltinReference builtin[] = {{RecordDomain::Object, 103}, {RecordDomain::Object, 1}};
    const auto builtins = std::span(builtin);
    const Reference rootRef{ReferenceTag::Builtin, RecordDomain::Object, 1};
    const Reference intType{ReferenceTag::Builtin, RecordDomain::Object, 103};
    std::vector<OwnedRecord> records;
    auto common = [](SymbolKind kind) {
        SymbolPayload result;
        result.kind = *WireEnum<SymbolKind>::encode(kind);
        result.name = StringId{1};
        return result;
    };
    auto addType = [&](uint64_t id, uint64_t owner, Reference type) {
        DeclaredTypePayload declared;
        declared.parent = localReference(ObjectId{owner});
        declared.type = type;
        records.push_back(
            {RecordKind::DeclaredType, id, *encodeDeclaredTypePayload(declared, builtins)});
    };
    ClassTypePayload cls;
    cls.common = common(SymbolKind::ClassType);
    cls.canonical = localReference(ObjectId{1});
    records.push_back({RecordKind::ClassType, 1, *encodeClassTypePayload(cls)});
    VariablePayload variable;
    variable.common = common(SymbolKind::Variable);
    variable.declaredType = ObjectId{3};
    variable.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Automatic);
    variable.flags = 1;
    variable.portBackrefs = {localReference(ObjectId{34}), localReference(ObjectId{35})};
    records.push_back({RecordKind::Variable, 2, *encodeVariablePayload(variable)});
    addType(3, 2, intType);
    ClassPropertyPayload property;
    property.common = common(SymbolKind::ClassProperty);
    property.declaredType = ObjectId{5};
    property.lifetime = 2;
    property.visibility = 2;
    property.randMode = 3;
    records.push_back({RecordKind::ClassProperty, 4, *encodeClassPropertyPayload(property)});
    addType(5, 4, localReference(ObjectId{1}));
    FormalArgumentPayload argument;
    argument.common = common(SymbolKind::FormalArgument);
    argument.declaredType = ObjectId{7};
    argument.lifetime = 2;
    argument.direction = 1;
    records.push_back({RecordKind::FormalArgument, 6, *encodeFormalArgumentPayload(argument)});
    addType(7, 6, intType);
    SubroutinePayload method;
    method.common = common(SymbolKind::Subroutine);
    method.declaredType = ObjectId{9};
    method.lifetime = 2;
    method.subroutineKind = method.visibility = 1;
    method.returnVariable = localReference(ObjectId{2});
    method.arguments = {localReference(ObjectId{6})};
    method.blocks = {localReference(ObjectId{13})};
    method.prototype = localReference(ObjectId{11});
    records.push_back({RecordKind::Subroutine, 8, *encodeSubroutinePayload(method)});
    addType(9, 8, intType);
    MethodPrototypePayload prototype;
    prototype.common = common(SymbolKind::MethodPrototype);
    prototype.declaredType = ObjectId{12};
    prototype.subroutineKind = prototype.visibility = 1;
    prototype.subroutineInitialized = true;
    prototype.subroutine = localReference(ObjectId{8});
    prototype.arguments = method.arguments;
    records.push_back({RecordKind::MethodPrototype, 11, *encodeMethodPrototypePayload(prototype)});
    addType(12, 11, intType);
    StatementBlockPayload block;
    block.common = common(SymbolKind::StatementBlock);
    block.blockKind = block.lifetime = 1;
    records.push_back({RecordKind::StatementBlock, 13, *encodeStatementBlockPayload(block)});
    TypeAliasPayload alias;
    alias.common = common(SymbolKind::TypeAlias);
    alias.targetType = ObjectId{15};
    alias.visibility = 1;
    alias.canonical = intType;
    alias.firstForward = localReference(ObjectId{16});
    records.push_back({RecordKind::TypeAlias, 14, *encodeTypeAliasPayload(alias, builtins)});
    addType(15, 14, intType);
    ForwardingTypedefPayload forward;
    forward.common = common(SymbolKind::ForwardingTypedef);
    forward.restriction = 1;
    records.push_back(
        {RecordKind::ForwardingTypedef, 16, *encodeForwardingTypedefPayload(forward)});
    NetTypePayload net;
    net.common = common(SymbolKind::NetType);
    net.declaredType = ObjectId{18};
    records.push_back({RecordKind::NetType, 17, *encodeNetTypePayload(net)});
    addType(18, 17, intType);
    ParameterSymbolPayload parameter;
    parameter.common = common(SymbolKind::Parameter);
    parameter.declaredType = ObjectId{20};
    parameter.flags = 3;
    parameter.value = ValueId{1};
    records.push_back({RecordKind::ParameterSymbol, 19, *encodeParameterSymbolPayload(parameter)});
    addType(20, 19, intType);
    NetPayload wire;
    wire.common = common(SymbolKind::Net);
    wire.declaredType = ObjectId{22};
    wire.netType = localReference(ObjectId{17});
    wire.expansionHint = *WireEnum<NetSymbol::ExpansionHint>::encode(NetSymbol::Vectored);
    wire.isImplicit = true;
    wire.delayInitialized = true;
    records.push_back({RecordKind::Net, 10, *encodeNetPayload(wire)});
    addType(22, 10, intType);
    TypeParameterPayload typeParameter;
    typeParameter.common = common(SymbolKind::TypeParameter);
    typeParameter.targetType = ObjectId{24};
    typeParameter.typeAlias = ObjectId{25};
    typeParameter.restriction = *WireEnum<ForwardTypeRestriction>::encode(
        ForwardTypeRestriction::Class);
    typeParameter.isLocal = true;
    records.push_back({RecordKind::TypeParameter, 23, *encodeTypeParameterPayload(typeParameter)});
    addType(24, 23, localReference(ObjectId{1}));
    TypeAliasPayload hiddenAlias;
    hiddenAlias.common = common(SymbolKind::TypeAlias);
    hiddenAlias.targetType = ObjectId{26};
    hiddenAlias.visibility = 1;
    hiddenAlias.canonical = localReference(ObjectId{1});
    records.push_back({RecordKind::TypeAlias, 25, *encodeTypeAliasPayload(hiddenAlias)});
    DeclaredTypePayload aliasTarget;
    aliasTarget.parent = localReference(ObjectId{25});
    aliasTarget.hasLink = true;
    aliasTarget.link = localReference(ObjectId{24});
    records.push_back({RecordKind::DeclaredType, 26, *encodeDeclaredTypePayload(aliasTarget)});
    auto tree = SyntaxTree::fromText("module m; assign a=1; endmodule");
    REQUIRE(tree->diagnostics().empty());
    auto deferredSyntax = tree->root().as<ModuleDeclarationSyntax>().members[0];
    PackagePayload package;
    package.common = common(SymbolKind::Package);
    package.defaultNetType = localReference(ObjectId{17});
    package.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Automatic);
    package.hasExportAll = true;
    package.usesTimeScale = true;
    records.push_back({RecordKind::Package, 27, *encodePackagePayload(package)});
    ImportPayload imported;
    imported.common = common(SymbolKind::ExplicitImport);
    imported.packageName = imported.importName = StringId{1};
    imported.initialized = true;
    imported.package = localReference(ObjectId{27});
    imported.imported = localReference(ObjectId{19});
    records.push_back({RecordKind::PackageImport, 28, *encodeImportPayload(imported)});
    imported.common = common(SymbolKind::WildcardImport);
    imported.common.name = StringId{2};
    imported.importName = {};
    imported.imported = {};
    records.push_back({RecordKind::PackageImport, 29, *encodeImportPayload(imported)});
    DeferredMemberPayload deferred;
    deferred.common = common(SymbolKind::DeferredMember);
    deferred.common.name = StringId{2};
    deferred.node = SyntaxId{1};
    records.push_back({RecordKind::DeferredMember, 30, *encodeDeferredMemberPayload(deferred)});
    CompilationUnitPayload unit;
    unit.common = common(SymbolKind::CompilationUnit);
    unit.library = {ReferenceTag::Local, RecordDomain::Library, 1};
    records.push_back({RecordKind::CompilationUnit, 33, *encodeCompilationUnitPayload(unit)});
    DefinitionPayload definition;
    definition.common = common(SymbolKind::Definition);
    definition.parent = localReference(ObjectId{33});
    definition.defaultNetType = localReference(ObjectId{17});
    definition.library = unit.library;
    definition.kind = *WireEnum<DefinitionKind>::encode(DefinitionKind::Module);
    definition.lifetime = *WireEnum<VariableLifetime>::encode(VariableLifetime::Static);
    definition.unconnectedDrive = *WireEnum<UnconnectedDrive>::encode(UnconnectedDrive::None);
    for (uint64_t id : {31, 32}) {
        definition.common.name = StringId{id - 28};
        definition.index = uint32_t(id);
        records.push_back({RecordKind::Definition, id, *encodeDefinitionPayload(definition)});
    }
    PortPayload port;
    port.common = common(SymbolKind::Port);
    port.internalSymbol = localReference(ObjectId{2});
    port.type = intType;
    port.direction = *WireEnum<ArgumentDirection>::encode(ArgumentDirection::Out);
    port.flags = 2;
    for (uint64_t id : {34, 35})
        records.push_back({RecordKind::Port, id, *encodePortPayload(port, builtins)});
    auto parentId = [](uint64_t id) -> uint64_t {
        switch (id) {
            case 4:
            case 8:
            case 11:
                return 1;
            case 6:
            case 13:
                return 8;
            case 19:
                return 27;
            default:
                return 33;
        }
    };
    std::vector<OwnedRecord> scopes;
    for (auto& record : records) {
        if (!isSymbolRecordKind(record.kind))
            continue;
        auto parent = record.id == 33 ? rootRef : localReference(ObjectId{parentId(record.id)});
        uint32_t index = record.id == 33 ? 1 : record.id == 25 ? 0 : uint32_t(record.id);
        scopes.push_back(
            {RecordKind::SymbolScope, 0,
             *encodeSymbolScopePayload({ObjectId{record.id}, parent, index}, builtins)});
        if (!isScopeRecordKind(record.kind))
            continue;
        ScopePayload scope;
        scope.owner = localReference(ObjectId{record.id});
        for (auto& member : records) {
            if (isSymbolRecordKind(member.kind) && member.id != 33 && member.id != 25 &&
                member.id != 34 && member.id != 35 && parentId(member.id) == record.id)
                scope.members.push_back({localReference(ObjectId{member.id}), uint32_t(member.id)});
        }
        std::ranges::sort(scope.members, {}, &ScopePayload::Member::index);
        if (record.id == 33) {
            scope.flags = 1 | 16 | 32;
            scope.names = {{StringId{3}, localReference(ObjectId{31})},
                           {StringId{4}, localReference(ObjectId{32})}};
            scope.imports = {localReference(ObjectId{29})};
            scope.importedNames = {{StringId{1}, localReference(ObjectId{19})}};
        }
        if (record.id == 27)
            scope.names = {{StringId{1}, localReference(ObjectId{19})}};
        scopes.push_back({RecordKind::ScopeState, 0, *encodeScopePayload(scope)});
    }
    records.insert(records.end(), std::make_move_iterator(scopes.begin()),
                   std::make_move_iterator(scopes.end()));
    std::vector<RecordInput> inputs;
    for (auto& record : records)
        inputs.push_back({record.kind, record.id, record.payload});
    for (bool reverse : {false, true}) {
        if (reverse)
            std::reverse(inputs.begin(), inputs.end());
        auto image = writeRecordTables(inputs, {});
        REQUIRE(image);
        auto view = RecordTableView::read(*image);
        REQUIRE(view);
        Compilation destination;
        auto objects = RestoredSymbolTable::create(destination, *view, builtins);
        REQUIRE(objects);
        REQUIRE(objects->getRecordIndex(ObjectId{10}));
        REQUIRE(objects->getRecordIndex(ObjectId{17}));
        CHECK(*objects->getRecordIndex(ObjectId{10}) < *objects->getRecordIndex(ObjectId{17}));
        auto string = [](StringId id) -> nonstd::expected<std::string_view, std::string> {
            switch (id.value) {
                case 2:
                    return ""sv;
                case 3:
                    return "first"sv;
                case 4:
                    return "second"sv;
                default:
                    return "item"sv;
            }
        };
        auto location = [](LocationId) -> nonstd::expected<SourceLocation, std::string> {
            return SourceLocation{};
        };
        auto syntax = [&](SyntaxId id) -> const SyntaxNode* {
            return id.value == 1 ? deferredSyntax : nullptr;
        };
        auto symbol = [&](const Reference& ref) -> const Symbol* {
            REQUIRE(ref.tag != ReferenceTag::Local);
            if (ref == rootRef)
                return &CompilationRegistrationSnapshotAccess::getRoot(destination);
            return ref == intType ? &destination.getIntType() : nullptr;
        };
        auto declared = [](const Reference&) -> const DeclaredType* { return nullptr; };
        auto expression = [](const Reference&) -> const Expression* { return nullptr; };
        auto statement = [](const Reference&) -> const Statement* { return nullptr; };
        auto timing = [](const Reference&) -> const TimingControl* { return nullptr; };
        auto dimensions = [](const Reference&) -> const VariableDimensions* { return nullptr; };
        auto library = [&](const Reference&) { return &destination.getDefaultLibrary(); };
        const ConstantValue cachedValue(SVInt(32, 42, true));
        auto value = [&](ValueId id) -> const ConstantValue* {
            return id.value == 1 ? &cachedValue : nullptr;
        };
        auto restoredTree = [](const Reference&) -> const SyntaxTree* { return nullptr; };
        SemanticRestoreContext context{string,     location,     syntax,  symbol,     declared,
                                       expression, statement,    timing,  dimensions, library,
                                       value,      restoredTree, builtins};
        std::vector<ObjectId> symbols, types;
        for (auto& record : view->getRecords()) {
            if (isSymbolRecordKind(RecordKind(record.kind)))
                symbols.push_back(ObjectId{record.id});
            else if (record.kind == uint32_t(RecordKind::DeclaredType))
                types.push_back(ObjectId{record.id});
        }
        if (reverse) {
            std::reverse(symbols.begin(), symbols.end());
            std::reverse(types.begin(), types.end());
        }
        Compilation foreign;
        CHECK_FALSE(allocateSemanticSymbol(foreign, *view, *objects, ObjectId{2}, context));
        CHECK(objects->getSymbol(ObjectId{2}) == nullptr);
        SyntaxGraphLimits limit;
        limit.maxObjects = 0;
        CHECK_FALSE(
            allocateSemanticSymbol(destination, *view, *objects, symbols.front(), context, limit));
        limit.maxObjects = 100;
        limit.maxBytes = 0;
        CHECK_FALSE(
            allocateSemanticSymbol(destination, *view, *objects, symbols.front(), context, limit));
        CHECK_FALSE(allocateSemanticSymbol(destination, *view, *objects, ObjectId{10}, context));
        CHECK(objects->getSymbol(ObjectId{10}) == nullptr);
        CHECK_FALSE(allocateSemanticSymbol(destination, *view, *objects, ObjectId{23}, context));
        CHECK(objects->getSymbol(ObjectId{23}) == nullptr);
        REQUIRE(allocateSemanticSymbols(destination, *view, *objects, context));
        CHECK_FALSE(allocateSemanticSymbols(destination, *view, *objects, context));
        CHECK(objects->allBound());
        CHECK_FALSE(restoreSemanticSymbol(foreign, *view, *objects, ObjectId{2}, context));
        CHECK_FALSE(allocateSemanticSymbol(destination, *view, *objects, ObjectId{3}, context));
        for (auto id : symbols)
            REQUIRE(restoreSemanticSymbol(destination, *view, *objects, id, context));
        for (auto id : types)
            REQUIRE(restoreSemanticDeclaredType(*view, *objects, id, context));
        auto get = [&](uint64_t id) { return objects->getSymbol(ObjectId{id}); };
        auto methodState = SubroutineSnapshotAccess::capture(destination,
                                                             get(8)->as<SubroutineSymbol>());
        auto prototypeState = MethodPrototypeSnapshotAccess::capture(
            destination, get(11)->as<MethodPrototypeSymbol>());
        REQUIRE(methodState);
        REQUIRE(prototypeState);
        CHECK(methodState->prototype == get(11));
        CHECK(prototypeState->subroutine == &get(8)->as<SubroutineSymbol>());
        CHECK(methodState->returnVariable == get(2));
        CHECK(methodState->arguments[0] == get(6));
        CHECK(methodState->blocks[0] == get(13));
        CHECK(methodState->body == nullptr);
        CHECK(get(2)->as<VariableSymbol>().lifetime == VariableLifetime::Automatic);
        CHECK(get(2)->as<VariableSymbol>().flags.has(VariableFlags::Const));
        auto& prop = get(4)->as<ClassPropertySymbol>();
        CHECK(prop.visibility == Visibility::Protected);
        CHECK(prop.randMode == RandMode::RandC);
        CHECK(&prop.getType() == get(1));
        CHECK(get(14)->as<TypeAliasType>().getFirstForwardDecl() == get(16));
        CHECK(&get(14)->as<TypeAliasType>().getCanonicalType() == &destination.getIntType());
        CHECK(&get(17)->as<NetType>().getDataType() == &destination.getIntType());
        auto& restoredNet = get(10)->as<NetSymbol>();
        CHECK(&restoredNet.netType == get(17));
        CHECK(&restoredNet.getType() == &destination.getIntType());
        auto netState = NetSnapshotAccess::capture(destination, restoredNet);
        REQUIRE(netState);
        CHECK(netState->expansionHint == NetSymbol::Vectored);
        CHECK(netState->isImplicit);
        REQUIRE(netState->delay.has_value());
        CHECK(*netState->delay == nullptr);
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{10}, context));
        auto& restoredTypeParam = get(23)->as<TypeParameterSymbol>();
        CHECK(&restoredTypeParam.getTypeAlias() == get(25));
        CHECK(restoredTypeParam.typeRestriction == ForwardTypeRestriction::Class);
        CHECK(restoredTypeParam.isLocalParam());
        CHECK_FALSE(restoredTypeParam.isPortParam());
        auto aliasTargetState = DeclaredTypeSnapshotAccess::capture(
            get(25)->as<TypeAliasType>().targetType);
        REQUIRE(aliasTargetState);
        CHECK(aliasTargetState->hasLink);
        CHECK(aliasTargetState->link == &restoredTypeParam.targetType);
        CHECK(aliasTargetState->type == nullptr);
        CHECK(&restoredTypeParam.targetType.getType() == get(1));
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{23}, context));
        auto& restoredPackage = get(27)->as<PackageSymbol>();
        CHECK(&restoredPackage.defaultNetType == get(17));
        CHECK(restoredPackage.defaultLifetime == VariableLifetime::Automatic);
        CHECK(restoredPackage.hasExportAll);
        CHECK(restoredPackage.usesTimeScale);
        CHECK(restoredPackage.getFirstMember() == nullptr);
        auto explicitState = ImportSnapshotAccess::capture(destination, *get(28));
        auto wildcardState = ImportSnapshotAccess::capture(destination, *get(29));
        REQUIRE(explicitState);
        REQUIRE(wildcardState);
        CHECK(explicitState->initialized);
        CHECK(explicitState->package == get(27));
        CHECK(explicitState->imported == get(19));
        CHECK(explicitState->packageName == "item");
        CHECK(explicitState->importName == "item");
        CHECK(wildcardState->initialized);
        CHECK(wildcardState->package == get(27));
        auto deferredState = DeferredMemberSnapshotAccess::capture(destination, *get(30));
        REQUIRE(deferredState);
        CHECK(deferredState->node == deferredSyntax);
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{27}, context));
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{28}, context));
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{29}, context));
        auto& param = get(19)->as<ParameterSymbol>();
        auto paramState = ParameterSymbolSnapshotAccess::capture(destination, param);
        REQUIRE(paramState);
        CHECK(paramState->isLocal);
        CHECK(paramState->isPort);
        CHECK(paramState->value == &cachedValue);
        CHECK(&param.getType() == &destination.getIntType());
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{19}, context));
        auto incompatible = destination.emplace<ParameterSymbol>("", SourceLocation{}, false, true);
        CHECK_FALSE(
            ParameterSymbolSnapshotAccess::restore(destination, *incompatible, *paramState));
        for (auto id : symbols)
            CHECK(objects->getSymbol(id)->getParentScope() == nullptr);
        auto first = &get(31)->as<DefinitionSymbol>();
        auto second = &get(32)->as<DefinitionSymbol>();
        CHECK(first->name == "first");
        CHECK(second->name == "second");
        CHECK(&first->defaultNetType == get(17));
        CHECK(first->parameters.empty());
        CHECK(first->getInstanceCount() == 0);
        CHECK_FALSE(restoreSemanticSymbol(destination, *view, *objects, ObjectId{31}, context));
        DefinitionRegistrySnapshot registry;
        registry.ownedDefinitions = {second, first};
        registry.names = {{"first", nullptr, {first}, false}, {"second", nullptr, {second}, false}};
        CHECK_FALSE(objects->adoptDefinitions(registry)); // Parents are not yet published.
        CHECK_FALSE(restoreSemanticParents(destination, *view, *objects, context));
        CHECK_FALSE(restoreSemanticPortBackrefs(destination, *view, *objects, context));
        CHECK(get(25)->getParentScope() == nullptr);
        Compilation foreignPublication;
        CHECK_FALSE(restoreSemanticScopes(foreignPublication, *view, *objects, context));
        SyntaxGraphLimits publicationLimits;
        publicationLimits.maxBytes = 0;
        CHECK_FALSE(
            restoreSemanticScopes(destination, *view, *objects, context, publicationLimits));
        REQUIRE(restoreSemanticScopes(destination, *view, *objects, context));
        CHECK_FALSE(restoreSemanticScopes(destination, *view, *objects, context));
        CHECK(get(25)->getParentScope() == nullptr); // Hidden alias is absent from members.
        CHECK_FALSE(restoreSemanticParents(destination, *view, *objects, context));
        auto& restoredUnit = get(33)->as<CompilationUnitSymbol>();
        CHECK(restoredUnit.getParentScope() == nullptr);
        CompilationRegistrationSnapshot registration;
        registration.root.members = {{&restoredUnit, 1}};
        registration.units = {&restoredUnit};
        registration.libraries = {&destination.getDefaultLibrary()};
        REQUIRE(CompilationRegistrationSnapshotAccess::restore(destination, registration));
        REQUIRE(restoreSemanticParents(destination, *view, *objects, context));
        auto& linkedValue = get(2)->as<VariableSymbol>();
        CHECK(linkedValue.getFirstPortBackref() == nullptr);
        REQUIRE(restoreSemanticPortBackrefs(destination, *view, *objects, context));
        CHECK_FALSE(restoreSemanticPortBackrefs(destination, *view, *objects, context));
        auto firstPort = linkedValue.getFirstPortBackref();
        REQUIRE(firstPort);
        CHECK(firstPort->port == get(34));
        auto secondPort = firstPort->getNextBackreference();
        REQUIRE(secondPort);
        CHECK(secondPort->port == get(35));
        CHECK(secondPort->getNextBackreference() == nullptr);
        CHECK(get(34)->as<PortSymbol>().internalSymbol == &linkedValue);
        auto portState = PortSnapshotAccess::capture(destination, get(35)->as<PortSymbol>());
        REQUIRE(portState);
        CHECK(portState->type == &destination.getIntType());
        CHECK(portState->internalExpr == nullptr);
        CHECK(get(25)->getParentScope() == &restoredUnit);
        CHECK(uint32_t(get(25)->getIndex()) == 0);
        auto scopeState = ScopeSnapshotAccess::capture(restoredUnit);
        CHECK(scopeState.needsElaboration);
        REQUIRE(scopeState.imports);
        CHECK(scopeState.imports->hasForceElaborated);
        REQUIRE(scopeState.imports->directives.size() == 1);
        CHECK(scopeState.imports->directives[0] == get(29));
        REQUIRE(scopeState.imports->importedSymbols.size() == 1);
        CHECK(scopeState.imports->importedSymbols[0].second == get(19));
        for (auto& member : scopeState.members)
            CHECK(member.symbol != get(25));
        CHECK(restoredPackage.getUnelaboratedNameMap().at("item") == get(19));
        auto invalidRegistry = registry;
        invalidRegistry.ownedDefinitions = {first, first};
        CHECK_FALSE(objects->adoptDefinitions(invalidRegistry));
        REQUIRE(objects->adoptDefinitions(registry));
        auto adopted = DefinitionRegistrySnapshotAccess::capture(destination);
        REQUIRE(adopted);
        CHECK(adopted->ownedDefinitions == registry.ownedDefinitions);
        CHECK(first->getParentScope() == &get(33)->as<CompilationUnitSymbol>());
        CHECK_FALSE(restoreSemanticDeclaredType(*view, *objects, ObjectId{1}, context));
    }
}
