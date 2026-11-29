-- Semente isolada para validação real dos gatilhos (Task 7).
INSERT INTO workspaces (id, name, description, created_at)
VALUES ('ws-p10t7', 'Principal', 'perfil isolado p10t7', '2026-11-29T18:30:00.000Z');

-- sessão: um arranque com consentimento válido e acção delay inofensiva.
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('start-a', 'ws-p10t7', 'Inicio Sessao', 'sessionStart', 1,
        '[{"id":"act-start-a","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '', 0, 1, 1, 1, '[]', 1);

-- segundo registo, usado no editor para exercitar registerTriggers(false).
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('start-b', 'ws-p10t7', 'Editar e Guardar', 'manual', 1,
        '[{"id":"act-start-b","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '', 0, 1, 1, 1, '[]', 1);

-- ficheiro criado: pasta vigiada existe, ficheiro ainda não.
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-once', 'ws-p10t7', 'Ficheiro Criado', 'fileAppeared', 1,
        '[{"id":"act-file-once","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/watch/entrada.txt', 0, 1, 1, 1, '[]', 1);

-- ficheiro já existente antes do registo: não deve disparar.
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-pre', 'ws-p10t7', 'Ficheiro Preexistente', 'fileAppeared', 1,
        '[{"id":"act-file-pre","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/watch-pre/entrada.txt', 0, 1, 1, 1, '[]', 1);

-- pasta-mãe ausente: estatuto "trigger path unavailable", sem observador.
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-noparent', 'ws-p10t7', 'Pasta Ausente', 'fileAppeared', 1,
        '[{"id":"act-file-noparent","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/sem-pasta/entrada.txt', 0, 1, 1, 1, '[]', 1);

-- pasta que passa a symlink para fora das raízes permitidas enquanto a app corre.
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-symlink', 'ws-p10t7', 'Symlink', 'fileAppeared', 1,
        '[{"id":"act-file-symlink","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/watch-link/entrada.txt', 0, 1, 1, 1, '[]', 1);

-- revogação durante execução: atraso longo o suficiente para alterar a DB.
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('file-revoke', 'ws-p10t7', 'Revogar Em Execucao', 'fileAppeared', 1,
        '[{"id":"act-file-revoke","type":"delay","target":"","delayMs":3000,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '/tmp/opencode/p10t7/home/watch-revoke/entrada.txt', 0, 1, 1, 1, '[]', 1);

-- temporizador com intervalo mínimo de produção (60000 ms).
INSERT INTO automations (id, workspace_id, name, trigger, enabled, actions, trigger_path,
                         trigger_interval_ms, consent_given, consent_revision,
                         consent_revision_at_grant, granted_permissions, permissions_version)
VALUES ('timer-main', 'ws-p10t7', 'Temporizador', 'timer', 1,
        '[{"id":"act-timer-main","type":"delay","target":"","delayMs":80,"conditions":[],"requiredPermissions":[],"confirmBeforeRun":false}]',
        '', 60000, 1, 1, 1, '[]', 1);
