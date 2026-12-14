/*
 * ChordTableEditor.cpp - window for editing the chord table
 *
 * Copyright (c) 2016-2026 Riki Sluga <rikislav/at/gmail.com>
 *
 * This file is part of LMMS - https://lmms.io
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public
 * License as published by the Free Software Foundation; either
 * version 2 of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public
 * License along with this program (see COPYING); if not, write to the
 * Free Software Foundation, Inc., 51 Franklin Street, Fifth Floor,
 * Boston, MA 02110-1301 USA.
 *
 */

#include "ChordTableEditor.h"

#include <QDir>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>

#include "AutomatableSlider.h"
#include "ChordTable.h"
#include "ComboBox.h"
#include "ConfigManager.h"
#include "ControllerConnection.h"
#include "DataFile.h"
#include "embed.h"
#include "Engine.h"
#include "FileDialog.h"
#include "FontHelper.h"
#include "GuiApplication.h"
#include "Knob.h"
#include "LcdSpinBox.h"
#include "LedCheckBox.h"
#include "MainWindow.h"
#include "Song.h"
#include "SubWindow.h"

namespace lmms::gui
{


ChordTableEditor::ChordTableEditor() :
	m_chordModel(nullptr, tr("Selected chord"))
{
	setWindowIcon(embed::getIconPixmap("chord"));
	setWindowTitle(tr("Chord table"));

	const auto table = Engine::chordTable();

	auto layout = new QVBoxLayout(this);
	auto topLayout = new QGridLayout();
	topLayout->setSpacing(3);
	topLayout->setColumnStretch(0, 1);
	layout->addLayout(topLayout);

	auto chordCombo = new ComboBox();
	chordCombo->setModel(&m_chordModel);
	topLayout->addWidget(chordCombo, 0, 0);

	m_nameEdit = new QLineEdit();
	m_nameEdit->setToolTip(tr("Name of the chord"));
	topLayout->addWidget(m_nameEdit, 1, 0);

	const auto addButton = [&](const QString& text, const QString& toolTip, int row, int column)
	{
		auto button = new QPushButton(text);
		button->setToolTip(toolTip);
		topLayout->addWidget(button, row, column);
		return button;
	};
	auto newButton = addButton(tr("New chord"), tr("Add a chord with a single note"), 0, 1);
	auto cloneButton = addButton(tr("Clone chord"), tr("Add a copy of this chord"), 1, 1);
	m_removeChordButton = addButton(tr("Delete chord"), tr("Remove this chord from the table"), 0, 2);
	auto resetButton = addButton(tr("Reset table"), tr("Go back to the built-in chords"), 1, 2);
	auto openButton = addButton(tr("Open"), tr("Replace the table with one from a file"), 0, 3);
	auto saveButton = addButton(tr("Save"), tr("Save the table to a file. It is also saved in the project."), 1, 3);
	auto addNoteButton = addButton(tr("Add note"), tr("Add a note to this chord"), 0, 4);

	auto scrollArea = new QScrollArea();
	scrollArea->setFrameStyle(QFrame::NoFrame);
	scrollArea->setWidgetResizable(true);
	m_notesWidget = new QWidget();
	m_notesLayout = new QHBoxLayout(m_notesWidget);
	m_notesLayout->setContentsMargins(0, 0, 0, 0);
	m_notesLayout->setSpacing(3);
	m_notesLayout->setAlignment(Qt::AlignLeft | Qt::AlignTop);
	scrollArea->setWidget(m_notesWidget);
	layout->addWidget(scrollArea, 1);

	connect(newButton, &QPushButton::clicked, this, &ChordTableEditor::addChord);
	connect(cloneButton, &QPushButton::clicked, this, &ChordTableEditor::cloneChord);
	connect(m_removeChordButton, &QPushButton::clicked, this, &ChordTableEditor::removeChord);
	connect(resetButton, &QPushButton::clicked, this, &ChordTableEditor::resetTable);
	connect(openButton, &QPushButton::clicked, this, &ChordTableEditor::openFile);
	connect(saveButton, &QPushButton::clicked, this, &ChordTableEditor::saveFile);
	connect(addNoteButton, &QPushButton::clicked, this, [this, table]
	{
		table->addNote(m_chordModel.value());
		Engine::getSong()->setModified();
	});
	// textEdited is not emitted if the text is changed by the program
	connect(m_nameEdit, &QLineEdit::textEdited, this, [this, table](const QString& text)
	{
		table->renameChord(m_chordModel.value(), text);
		Engine::getSong()->setModified();
	});

	table->updateComboModel(m_chordModel);
	connect(&m_chordModel, &ComboBoxModel::dataChanged, this, &ChordTableEditor::updateForm);
	connect(table, &ChordTable::aboutToChange, this, &ChordTableEditor::clearNotes);
	connect(table, &ChordTable::changed, this, &ChordTableEditor::updateChords);
	connect(table, &ChordTable::chordRenamed, this, &ChordTableEditor::updateChordName);
	updateForm();

	SubWindow* subWin = getGUI()->mainWindow()->addWindowedWidget(this);
	subWin->setAttribute(Qt::WA_DeleteOnClose, false);
	setMinimumSize(480, 480);
	subWin->hide();
}




void ChordTableEditor::showChord(int index)
{
	m_chordModel.setValue(index);
	parentWidget()->show();
	show();
	setFocus();
	parentWidget()->raise();
}




void ChordTableEditor::clearNotes()
{
	while (auto item = m_notesLayout->takeAt(0))
	{
		delete item->widget();
		delete item;
	}
}




void ChordTableEditor::updateForm()
{
	clearNotes();

	const auto table = Engine::chordTable();
	const auto chord = table->chord(m_chordModel.value());
	if (chord == nullptr) { return; }

	// Do not move the cursor while the user is typing
	if (m_nameEdit->text() != chord->getName()) { m_nameEdit->setText(chord->getName()); }
	m_removeChordButton->setEnabled(table->size() > 1);

	for (int i = 0; i < chord->size(); ++i)
	{
		m_notesLayout->addWidget(createNoteWidget(chord->note(i), i));
	}
}




void ChordTableEditor::updateChords(int removedChord)
{
	{
		// The form is updated below, once
		const QSignalBlocker blocker(&m_chordModel);
		Engine::chordTable()->updateComboModel(m_chordModel, removedChord);
	}
	updateForm();
	update();
}




void ChordTableEditor::updateChordName(int index)
{
	const auto name = Engine::chordTable()->chord(index)->getName();
	m_chordModel.replaceItem(index, name);
	if (index == m_chordModel.value() && m_nameEdit->text() != name) { m_nameEdit->setText(name); }
}




QWidget* ChordTableEditor::createNoteWidget(ChordNote* note, int index)
{
	auto frame = new QFrame();
	frame->setFrameStyle(static_cast<int>(QFrame::Panel) | static_cast<int>(QFrame::Raised));
	auto layout = new QVBoxLayout(frame);
	layout->setSpacing(6);

	const auto addKnob = [&](const QString& label, const QString& hint, const QString& unit, FloatModel& model)
	{
		auto knob = new Knob(KnobType::Bright26, label, frame);
		knob->setModel(&model);
		knob->setHintText(hint, unit);
		layout->addWidget(knob, 0, Qt::AlignHCenter);
	};
	addKnob(tr("VOL"), tr("Volume, relative to the played note:"), "%", note->m_volumeModel);
	addKnob(tr("PAN"), tr("Panning, added to that of the played note:"), "", note->m_panningModel);

	addKnob(tr("LEN"), tr("Length. Stacked notes can only be shorter, arpeggio notes also longer:"), "%", note->m_lengthModel);

	auto keySpin = new LcdSpinBox(3, frame, tr("Key"));
	keySpin->setLabel(tr("KEY"));
	keySpin->setToolTip(tr("Distance from the played note in semitones"));
	keySpin->setModel(&note->m_keyModel);
	layout->addWidget(keySpin, 0, Qt::AlignHCenter);

	auto keySlider = new AutomatableSlider(frame, tr("Key"));
	keySlider->setOrientation(Qt::Vertical);
	keySlider->setModel(&note->m_keyModel);
	keySlider->setPageStep(1);
	keySlider->setFixedSize(26, 80);
	keySlider->setToolTip(keySpin->toolTip());
	layout->addWidget(keySlider, 0, Qt::AlignHCenter);

	const auto addLed = [&](const QString& label, const QString& toolTip, LedCheckBox::LedColor color, BoolModel& model)
	{
		auto led = new LedCheckBox(label, frame, label, color, false);
		led->setModel(&model);
		led->setToolTip(toolTip);
		layout->addWidget(led);
	};
	addLed(tr("Active"), tr("If off, the note is left out, as if it was not in the chord"),
		LedCheckBox::LedColor::Green, note->m_activeModel);
	addLed(tr("Silent"), tr("The note takes its place in the arpeggio, but is not heard"),
		LedCheckBox::LedColor::Red, note->m_silencedModel);
	addLed(tr("Random"), tr("Key and panning are random, between minus and plus their value"),
		LedCheckBox::LedColor::Yellow, note->m_randomModel);
	addLed(tr("Bare"), tr("Only the key is used. Volume, panning, length and \"Silent\" are ignored."),
		LedCheckBox::LedColor::Yellow, note->m_bareModel);

	// These buttons delete themselves by changing the table, so their clicks have to be queued
	auto cloneButton = new QPushButton(tr("Clone"));
	cloneButton->setToolTip(tr("Insert a copy after this note"));
	connect(cloneButton, &QPushButton::clicked, this, [this, index]
	{
		Engine::chordTable()->cloneNote(m_chordModel.value(), index);
		Engine::getSong()->setModified();
	}, Qt::QueuedConnection);
	layout->addWidget(cloneButton);

	auto removeButton = new QPushButton(tr("Delete"));
	removeButton->setEnabled(index > 0);
	removeButton->setToolTip(index > 0 ? tr("Remove this note") : tr("The first note can not be removed"));
	connect(removeButton, &QPushButton::clicked, this, [this, index] { removeNote(index); }, Qt::QueuedConnection);
	layout->addWidget(removeButton);

	// Ask to save the project after changes made by the user, but not after those made by automation
	for (AutomatableModel* model : std::initializer_list<AutomatableModel*>{&note->m_keyModel, &note->m_volumeModel,
		&note->m_panningModel, &note->m_lengthModel, &note->m_activeModel, &note->m_silencedModel, &note->m_randomModel, &note->m_bareModel})
	{
		connect(model, &Model::dataChanged, frame, [model]
		{
			if (model->controllerConnection() == nullptr && !model->isAutomated()) { Engine::getSong()->setModified(); }
		});
	}

	return frame;
}




bool ChordTableEditor::confirm(const QString& title, const QString& text)
{
	return QMessageBox::warning(this, title, text, QMessageBox::Ok | QMessageBox::Cancel) == QMessageBox::Ok;
}




QString ChordTableEditor::presetDir() const
{
	const QString dir = ConfigManager::inst()->userPresetsDir() + "ChordTable";
	QDir().mkpath(dir);
	return dir;
}




void ChordTableEditor::openFile()
{
	const QString fileName = FileDialog::getOpenFileName(this, tr("Open chord table"), presetDir(),
		tr("Chord tables (*.ctd)"));
	if (fileName.isEmpty() || !confirm(tr("Open chord table"),
		tr("All chords of this project will be replaced, and their automation is lost. Continue?"))) { return; }

	if (Engine::chordTable()->loadFile(fileName)) { Engine::getSong()->setModified(); }
	else { QMessageBox::critical(this, tr("Open chord table"), tr("%1 contains no chord table.").arg(fileName)); }
}




void ChordTableEditor::saveFile()
{
	FileDialog dialog(this, tr("Save chord table"), presetDir(), tr("Chord tables (*.ctd)"));
	dialog.setAcceptMode(FileDialog::AcceptSave);
	dialog.setFileMode(FileDialog::AnyFile);
	dialog.setDefaultSuffix("ctd");
	if (dialog.exec() != QDialog::Accepted || dialog.selectedFiles().isEmpty()) { return; }

	// Shows a message itself if it fails
	Engine::chordTable()->saveFile(dialog.selectedFiles().first());
}




void ChordTableEditor::resetTable()
{
	if (!confirm(tr("Reset chord table"),
		tr("All changes to the chords of this project will be lost, also their automation. Continue?"))) { return; }

	Engine::chordTable()->reset();
	Engine::getSong()->setModified();
}




void ChordTableEditor::addChord()
{
	m_chordModel.setValue(Engine::chordTable()->addChord());
	Engine::getSong()->setModified();
	m_nameEdit->setFocus();
	m_nameEdit->selectAll();
}




void ChordTableEditor::cloneChord()
{
	m_chordModel.setValue(Engine::chordTable()->cloneChord(m_chordModel.value()));
	Engine::getSong()->setModified();
}




void ChordTableEditor::removeChord()
{
	if (!confirm(tr("Delete chord"), tr("Instruments which use this chord will use the first one instead. Continue?")))
	{
		return;
	}
	Engine::chordTable()->removeChord(m_chordModel.value());
	Engine::getSong()->setModified();
}




void ChordTableEditor::removeNote(int index)
{
	Engine::chordTable()->removeNote(m_chordModel.value(), index);
	Engine::getSong()->setModified();
}


} // namespace lmms::gui
