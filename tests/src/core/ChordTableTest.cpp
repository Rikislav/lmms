/*
 * ChordTableTest.cpp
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

#include <QDomDocument>
#include <QObject>
#include <QTemporaryDir>
#include <QtTest>

#include "AutomationClip.h"
#include "AutomationTrack.h"
#include "ChordTable.h"
#include "ComboBoxModel.h"
#include "Engine.h"
#include "InstrumentFunctions.h"
#include "Song.h"
#include "volume.h"

using namespace lmms;

class ChordTableTest : public QObject
{
	Q_OBJECT

	static std::vector<int> keys(const Chord* chord)
	{
		std::vector<int> result;
		for (int i = 0; i < chord->size(); ++i) { result.push_back((*chord)[i]); }
		return result;
	}

private slots:
	void initTestCase() { Engine::init(true); }
	void cleanupTestCase() { Engine::destroy(); }
	void init() { Engine::chordTable()->reset(); }

	//! Stock projects refer to these by position
	void testBuiltInChords()
	{
		const auto table = Engine::chordTable();
		QVERIFY(table->size() >= 95);
		QCOMPARE(table->chord(0)->getName(), QString("octave"));
		QCOMPARE(keys(table->chord(1)), (std::vector{0, 4, 7}));
		QCOMPARE(table->chord(67)->getName(), QString("Major"));
		QCOMPARE(table->chord(94)->getName(), QString("Persian"));
		QCOMPARE(keys(table->chord(94)), (std::vector{0, 1, 4, 5, 6, 8, 11}));
		QCOMPARE(table->findByName("Major", false), table->chord(1));
		QCOMPARE(table->findByName("Major", true), table->chord(67));
		QVERIFY(table->chord(-1) == nullptr);
		QVERIFY(table->chord(table->size()) == nullptr);
	}

	//! Built-in chords must not change volume and panning
	void testDefaultNoteIsNeutral()
	{
		const auto note = Engine::chordTable()->chord(1)->note(1);
		for (int volume = MinVolume; volume <= MaxVolume; ++volume)
		{
			const auto result = note->applyTo(60, volume, -35);
			QCOMPARE(result.key, 64);
			QCOMPARE(static_cast<int>(result.volume), volume);
			QCOMPARE(static_cast<int>(result.panning), -35);
		}
	}

	void testNoteSettings()
	{
		const auto note = Engine::chordTable()->chord(1)->note(1);
		note->m_volumeModel.setValue(150);
		note->m_panningModel.setValue(80);
		auto result = note->applyTo(60, 180, 50);
		QCOMPARE(static_cast<int>(result.volume), 200);
		QCOMPARE(static_cast<int>(result.panning), 100);

		note->m_silencedModel.setValue(true);
		QCOMPARE(static_cast<int>(note->applyTo(60, 100, 0).volume), 0);
		note->m_bareModel.setValue(true);
		result = note->applyTo(60, 90, 10);
		QCOMPARE(static_cast<int>(result.volume), 90);
		QCOMPARE(static_cast<int>(result.panning), 10);

		note->m_lengthModel.setValue(50);
		QCOMPARE(note->lengthFactor(), 1.f);
		note->m_bareModel.setValue(false);
		QCOMPARE(note->lengthFactor(), 0.5f);

		note->m_randomModel.setValue(true);
		bool low = false;
		bool high = false;
		for (int i = 0; i < 1000; ++i)
		{
			const int key = note->applyTo(60, 100, 0).key;
			QVERIFY(key >= 56 && key <= 64);
			low |= key == 56;
			high |= key == 64;
		}
		QVERIFY(low && high);
	}

	void testInactiveNotes()
	{
		const auto chord = Engine::chordTable()->chord(1);
		chord->note(1)->m_activeModel.setValue(false);
		QCOMPARE(chord->activeSize(), 2);
		QVERIFY(chord->activeNote(1) == chord->note(2));
		QVERIFY(chord->activeNote(2) == nullptr);
	}

	void testRemovingKeepsSelection()
	{
		const auto table = Engine::chordTable();
		ComboBoxModel model;
		table->updateComboModel(model);
		connect(table, &ChordTable::changed, &model, [&](int removed) { table->updateComboModel(model, removed); });

		model.setValue(67);
		QVERIFY(table->removeChord(3));
		QCOMPARE(model.value(), 66);
		QCOMPARE(model.currentText(), QString("Major"));
		QVERIFY(table->removeChord(66));
		QCOMPARE(model.value(), 0);

		while (table->size() > 1) { QVERIFY(table->removeChord(table->size() - 1)); }
		QVERIFY(!table->removeChord(0));
		QCOMPARE(model.size(), 1);
	}

	void testFile()
	{
		const auto table = Engine::chordTable();
		const int index = table->cloneChord(1);
		table->renameChord(index, "Mine");
		table->addNote(index);
		table->chord(index)->note(3)->m_keyModel.setValue(-12);
		table->chord(index)->note(3)->m_panningModel.setValue(-40);
		table->chord(index)->note(3)->m_lengthModel.setValue(150);

		QTemporaryDir dir;
		const QString fileName = dir.filePath("test.ctd");
		QVERIFY(table->saveFile(fileName));
		table->reset();
		QVERIFY(table->findByName("Mine", false) == nullptr);
		QVERIFY(table->loadFile(fileName));
		const auto chord = table->chord(index);
		QCOMPARE(chord->getName(), QString("Mine"));
		QCOMPARE(keys(chord), (std::vector{0, 4, 7, -12}));
		QCOMPARE(chord->note(3)->m_panningModel.value(), -40.f);
		QCOMPARE(chord->note(3)->m_lengthModel.value(), 150.f);

		// Files from before the length was added
		QDomDocument doc;
		QDomElement element = doc.createElement("semitone");
		element.setAttribute("key", 3);
		Chord parent(nullptr, "Old");
		ChordNote note(&parent);
		note.loadSettings(element);
		QCOMPARE(note.m_keyModel.value(), 3);
		QCOMPARE(note.m_lengthModel.value(), 100.f);
	}

	//! An edited chord and its automation survive saving and loading the project.
	//! The next project starts with the built-in chords.
	void testProject()
	{
		const auto table = Engine::chordTable();
		const auto song = Engine::getSong();
		song->clearProject();
		const int builtInSize = table->size();

		const int index = table->addChord();
		table->renameChord(index, "Mine");
		table->chord(index)->note(0)->m_keyModel.setValue(5);

		auto track = Track::create(Track::Type::Automation, song);
		auto clip = dynamic_cast<AutomationClip*>(track->createClip(0));
		QVERIFY(clip->addObject(&table->chord(index)->note(0)->m_volumeModel));
		QVERIFY(table->chord(index)->note(0)->m_volumeModel.isAutomated());

		QTemporaryDir dir;
		const QString fileName = dir.filePath("test.mmp");
		QVERIFY(song->saveProjectFile(fileName));
		song->clearProject();
		QCOMPARE(table->size(), builtInSize);

		song->loadProject(fileName);
		QCOMPARE(table->size(), builtInSize + 1);
		QCOMPARE(table->chord(index)->getName(), QString("Mine"));
		QCOMPARE((*table->chord(index))[0], 5);
		QVERIFY(table->chord(index)->note(0)->m_volumeModel.isAutomated());
		song->clearProject();
	}

	//! A chord is found by its name if its position differs
	void testInstrumentFindsChordByName()
	{
		const auto table = Engine::chordTable();
		InstrumentFunctionNoteStacking stacking(nullptr);

		QDomDocument doc;
		QDomElement element = doc.createElement("test");
		element.setAttribute("chord", 2);
		element.setAttribute("chord-name", "minor");
		stacking.loadSettings(element);
		QDomElement saved = doc.createElement("saved");
		stacking.saveSettings(doc, saved);
		QCOMPARE(saved.attribute("chord").toInt(), 3);

		table->removeChord(0);
		saved = doc.createElement("saved");
		stacking.saveSettings(doc, saved);
		QCOMPARE(saved.attribute("chord").toInt(), 2);
		QCOMPARE(saved.attribute("chord-name"), QString("minor"));
	}
};

QTEST_GUILESS_MAIN(ChordTableTest)
#include "ChordTableTest.moc"
