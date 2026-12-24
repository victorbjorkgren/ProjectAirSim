// Copyright (C) Microsoft Corporation. 
// Copyright (C) 2025 IAMAI CONSULTING CORP

// MIT License. All rights reserved.

#include "core_sim/actor.hpp"
#include "core_sim/actor/robot.hpp"
#include "core_sim/simulator.hpp"
#include "core_sim/transforms/transform_utils.hpp"
#include "fast_physics.hpp"
#include "gtest/gtest.h"
#include "test_data/physics_test_config.hpp"  // defines physics_test_config
#include "test_data/physics_test_rover_config.hpp"  // defines physics_test_diffdrive_rover_config, physics_test_ackermann_rover_config, physics_test_degenerate_trackwidth_rover_config, physics_test_two_wheel_rover_config, physics_test_diffdrive_rover_engine_disabled_config, physics_test_diffdrive_rover_centerline_wheel_config, physics_test_near_zero_trackwidth_rover_config, physics_test_one_wheel_rover_config, physics_test_diffdrive_rover_centerline_no_left_config

namespace microsoft {
namespace projectairsim {

class TestFastPhysicsBody : public FastPhysicsBody {
 public:
  using FastPhysicsBody::ExternalWrenchEntry;

 public:
  TestFastPhysicsBody() {}
  explicit TestFastPhysicsBody(const Robot& robot) : FastPhysicsBody(robot) {}

  void SetExternalWrench(Wrench wrench) { external_wrench_ = wrench; }
  void SetEnvGravity(Vector3 gravity) { env_gravity_ = gravity; }
  void SetIsGrounded(bool is_grounded) { is_grounded_ = is_grounded; }
  void SetHasWheels(bool has_wheels) { has_wheels_ = has_wheels; }
  void SetKinematics(Kinematics kinematics) { kinematics_ = kinematics; }
  void SetCollisionInfo(CollisionInfo col_info) { collision_info_ = col_info; }
  void SetExternalWrenchEntries(
      std::vector<ExternalWrenchEntry> external_wrench_entries) {
    external_wrench_entries_ = external_wrench_entries;
  }
  void SetExternalForce(const std::vector<float>& ext_force) {
    ext_force_ = Vector3(ext_force[0], ext_force[1], ext_force[2]);
  }
  Wrench GetExternalWrench() { return external_wrench_; }
  Vector3 GetEnvGravity() { return env_gravity_; }
  float GetEnvAirDensity() { return env_air_density_; }
  float GetRoverLength() { return rover_length_; }
  float GetTrackWidth() { return track_width_; }
};

}  // namespace projectairsim
}  // namespace microsoft

namespace projectairsim = microsoft::projectairsim;

// -----------------------------------------------------------------------------
// class FastPhysicsBody

TEST(FastPhysicsBody, Constructor) {
  auto body = std::make_unique<projectairsim::FastPhysicsBody>();
  EXPECT_NE(body, nullptr);
}

TEST(FastPhysicsBody, BasePhysicsSetGetName) {
  projectairsim::FastPhysicsBody body;
  EXPECT_EQ(body.GetName(), "");

  body.SetName("Test_Name");
  EXPECT_EQ(body.GetName(), "Test_Name");
}

TEST(FastPhysicsBody, BasePhysicsSetGetMass) {
  projectairsim::FastPhysicsBody body;
  body.SetMass(4.0);
  EXPECT_FLOAT_EQ(body.GetMass(), 4.0f);
  EXPECT_FLOAT_EQ(body.GetMassInv(), 0.25f);
}

TEST(FastPhysicsBody, BasePhysicsSetGetInertia) {
  projectairsim::FastPhysicsBody body;
  projectairsim::Matrix3x3 inertia;
  inertia << 1., 0., 0., 0., 2., 0., 0., 0., 3.;
  body.SetInertia(inertia);
  EXPECT_EQ(body.GetInertia(), inertia);
  EXPECT_EQ(body.GetInertiaInv(), inertia.inverse());
}

TEST(FastPhysicsBody, GetPhysicsType) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_config);
  auto& scene = simulator.GetScene();
  auto actors = scene.GetActors();
  EXPECT_EQ(actors.size(), 1);

  for (auto actor_ref : actors) {
    if (actor_ref.get().GetType() == projectairsim::ActorType::kRobot) {
      auto& sim_robot = dynamic_cast<projectairsim::Robot&>(actor_ref.get());
      projectairsim::FastPhysicsBody body(sim_robot);
      EXPECT_EQ(body.GetPhysicsType(),
                projectairsim::PhysicsType::kFastPhysics);
    }
  }
}

TEST(FastPhysicsBody, CalculateExternalWrench) {
  projectairsim::TransformTree::RefFrame refframe("TestBody");
  projectairsim::TransformTree transform_tree;
  projectairsim::TestFastPhysicsBody body;
  projectairsim::Kinematics kin;

  // Wrenches are in the "TestBody" reference frame which is a child of the
  // global frame
  transform_tree.Register(refframe,
                          projectairsim::TransformTree::kRefFrameGlobal);

  kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  body.SetKinematics(kin);

  std::vector<projectairsim::TestFastPhysicsBody::ExternalWrenchEntry>
      wrench_entries;
  projectairsim::WrenchPoint wrench_pt1;
  projectairsim::WrenchPoint wrench_pt2;
  projectairsim::Vector3 force_ans;
  projectairsim::Vector3 torque_ans;
  projectairsim::Wrench ext_wrench;

  // Cancelled force on Y axis, reactive torque on Z axis
  wrench_entries.clear();
  wrench_pt1.position = {1., 0., 0.};
  wrench_pt1.wrench = projectairsim::Wrench({0., 2., 0.}, {0., 0., 0.});
  wrench_entries.emplace_back(&wrench_pt1, &refframe);

  wrench_pt2.position = {2., 0., 0.};
  wrench_pt2.wrench = projectairsim::Wrench({0., -2., 0.}, {0., 0., 0.});
  wrench_entries.emplace_back(&wrench_pt2, &refframe);

  body.SetExternalWrenchEntries(wrench_entries);
  body.CalculateExternalWrench();

  ext_wrench = body.GetExternalWrench();
  force_ans = {0., 0., 0.};
  EXPECT_EQ(ext_wrench.force, force_ans);

  torque_ans = {0., 0., -2.};
  EXPECT_EQ(ext_wrench.torque, torque_ans);

  // Additive force on Y axis, cancelled torque on Z axis
  wrench_entries.clear();
  wrench_pt1.position = {1., 0., 0.};
  wrench_pt1.wrench = projectairsim::Wrench({0., 2., 0.}, {0., 0., 0.});
  wrench_entries.emplace_back(&wrench_pt1, &refframe);

  wrench_pt2.position = {2., 0., 0.};
  wrench_pt2.wrench = projectairsim::Wrench({0., -1., 0.}, {0., 0., 0.});
  wrench_entries.emplace_back(&wrench_pt2, &refframe);

  body.SetExternalWrenchEntries(wrench_entries);
  body.CalculateExternalWrench();

  ext_wrench = body.GetExternalWrench();
  force_ans = {0., 1., 0.};
  EXPECT_EQ(ext_wrench.force, force_ans);

  torque_ans = {0., 0., 0.};
  EXPECT_EQ(ext_wrench.torque, torque_ans);

  // Additive force on Y axis, reaction torque on Z axis
  wrench_entries.clear();
  wrench_pt1.position = {1., 0., 0.};
  wrench_pt1.wrench = projectairsim::Wrench({0., 2., 0.}, {0., 0., 0.});
  wrench_entries.emplace_back(&wrench_pt1, &refframe);

  wrench_pt2.position = {2., 0., 0.};
  wrench_pt2.wrench = projectairsim::Wrench({0., 1., 0.}, {0., 0., 0.});
  wrench_entries.emplace_back(&wrench_pt2, &refframe);

  body.SetExternalWrenchEntries(wrench_entries);
  body.CalculateExternalWrench();

  ext_wrench = body.GetExternalWrench();
  force_ans = {0., 3., 0.};
  EXPECT_EQ(ext_wrench.force, force_ans);

  torque_ans = {0., 0., 4.};
  EXPECT_EQ(ext_wrench.torque, torque_ans);

  // Additive force on Y axis, additive torque on Z axis
  wrench_entries.clear();
  wrench_pt1.position = {1., 0., 0.};
  wrench_pt1.wrench = projectairsim::Wrench({0., 2., 0.}, {0., 0., 1.});
  wrench_entries.emplace_back(&wrench_pt1, &refframe);

  wrench_pt2.position = {2., 0., 0.};
  wrench_pt2.wrench = projectairsim::Wrench({0., 1., 0.}, {0., 0., 2.});
  wrench_entries.emplace_back(&wrench_pt2, &refframe);

  body.SetExternalWrenchEntries(wrench_entries);
  body.CalculateExternalWrench();

  ext_wrench = body.GetExternalWrench();
  force_ans = {0., 3., 0.};
  EXPECT_EQ(ext_wrench.force, force_ans);

  torque_ans = {0., 0., 7.};
  EXPECT_EQ(ext_wrench.torque, torque_ans);

  // Additive force on Y axis, additive torque on Z axis, external force on Z
  // axis
  std::vector<float> ext_force{0., 0., 10.};
  body.SetExternalForce(ext_force);
  body.CalculateExternalWrench();

  ext_wrench = body.GetExternalWrench();
  force_ans = {0., 3., 10.};
  EXPECT_EQ(ext_wrench.force, force_ans);

  torque_ans = {0., 0., 7.};
  EXPECT_EQ(ext_wrench.torque, torque_ans);
}

TEST(FastPhysicsBody, CalculateInertia) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_config);
  auto& scene = simulator.GetScene();
  auto actors = scene.GetActors();
  EXPECT_EQ(actors.size(), 1);

  for (auto actor_ref : actors) {
    if (actor_ref.get().GetType() == projectairsim::ActorType::kRobot) {
      auto& sim_robot = dynamic_cast<projectairsim::Robot&>(actor_ref.get());
      projectairsim::FastPhysicsBody body(sim_robot);
      auto inertia = body.CalculateInertia(sim_robot.GetLinks());

      EXPECT_FLOAT_EQ(inertia(0, 0), 0.0152456462f);
      EXPECT_FLOAT_EQ(inertia(1, 1), 0.0169373136f);
      EXPECT_FLOAT_EQ(inertia(2, 2), 0.0318722911f);
      EXPECT_FLOAT_EQ(inertia(0, 1), 0.0);
      EXPECT_FLOAT_EQ(inertia(0, 2), 0.0);
      EXPECT_FLOAT_EQ(inertia(1, 0), 0.0);
      EXPECT_FLOAT_EQ(inertia(1, 2), 0.0);
      EXPECT_FLOAT_EQ(inertia(2, 0), 0.0);
      EXPECT_FLOAT_EQ(inertia(2, 1), 0.0);
    }
  }
}

TEST(FastPhysicsBody, InitializeDragFaces) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_config);
  auto& scene = simulator.GetScene();
  auto actors = scene.GetActors();
  EXPECT_EQ(actors.size(), 1);

  for (auto actor_ref : actors) {
    if (actor_ref.get().GetType() == projectairsim::ActorType::kRobot) {
      auto& sim_robot = dynamic_cast<projectairsim::Robot&>(actor_ref.get());
      projectairsim::FastPhysicsBody body;
      auto drag_faces = body.InitializeDragFaces(sim_robot.GetLinks());

      // Initialized 6 drag faces (2x per axis)
      EXPECT_EQ(drag_faces.size(), 6);

      // Check values of top/bottom faces
      projectairsim::Vector3 pos_ans = {0.0f, 0.0f, -0.0199999996f};
      EXPECT_EQ(drag_faces[0].position, pos_ans);
      EXPECT_EQ(drag_faces[1].position, -pos_ans);

      projectairsim::Vector3 normal_ans = {0.0f, 0.0f, -1.0f};
      EXPECT_EQ(drag_faces[0].normal, normal_ans);
      EXPECT_EQ(drag_faces[1].normal, -normal_ans);

      EXPECT_FLOAT_EQ(drag_faces[0].area, 0.18397322f);
      EXPECT_FLOAT_EQ(drag_faces[1].area, 0.18397322f);

      EXPECT_FLOAT_EQ(drag_faces[0].drag_factor, 0.162499994f);
      EXPECT_FLOAT_EQ(drag_faces[1].drag_factor, 0.162499994f);

      // Check values of left/right faces
      pos_ans = {0.0f, -0.0549999997f, 0.0f};
      EXPECT_EQ(drag_faces[2].position, pos_ans);
      EXPECT_EQ(drag_faces[3].position, -pos_ans);

      normal_ans = {0.0f, -1.0f, 0.0f};
      EXPECT_EQ(drag_faces[2].normal, normal_ans);
      EXPECT_EQ(drag_faces[3].normal, -normal_ans);

      EXPECT_FLOAT_EQ(drag_faces[2].area, 0.0163439997f);
      EXPECT_FLOAT_EQ(drag_faces[3].area, 0.0163439997f);

      EXPECT_FLOAT_EQ(drag_faces[2].drag_factor, 0.162499994f);
      EXPECT_FLOAT_EQ(drag_faces[3].drag_factor, 0.162499994f);

      // Check values of back/front faces
      pos_ans = {-0.0900000035f, 0.0f, 0.0f};
      EXPECT_EQ(drag_faces[4].position, pos_ans);
      EXPECT_EQ(drag_faces[5].position, -pos_ans);

      normal_ans = {-1.0f, 0.0f, 0.0f};
      EXPECT_EQ(drag_faces[4].normal, normal_ans);
      EXPECT_EQ(drag_faces[5].normal, -normal_ans);

      EXPECT_FLOAT_EQ(drag_faces[4].area, 0.0135439998f);
      EXPECT_FLOAT_EQ(drag_faces[5].area, 0.0135439998f);

      EXPECT_FLOAT_EQ(drag_faces[4].drag_factor, 0.162499994f);
      EXPECT_FLOAT_EQ(drag_faces[5].drag_factor, 0.162499994f);
    }
  }
}

TEST(FastPhysicsBody, ReadWriteRobotData) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_config);
  auto& scene = simulator.GetScene();
  auto actors = scene.GetActors();
  EXPECT_EQ(actors.size(), 1);

  for (auto actor_ref : actors) {
    if (actor_ref.get().GetType() == projectairsim::ActorType::kRobot) {
      auto& sim_robot = dynamic_cast<projectairsim::Robot&>(actor_ref.get());
      auto fp_body =
          std::make_shared<projectairsim::TestFastPhysicsBody>(sim_robot);

      EXPECT_FLOAT_EQ(fp_body->GetMass(), 1.0);

      projectairsim::Kinematics kin;
      fp_body->ReadRobotData();
      kin = fp_body->GetKinematics();

      EXPECT_FLOAT_EQ(kin.pose.position.x(), 0);
      EXPECT_FLOAT_EQ(kin.pose.position.y(), 0);
      EXPECT_FLOAT_EQ(kin.pose.position.z(), -4);

      EXPECT_FLOAT_EQ(fp_body->GetEnvGravity().z(),
                      projectairsim::EarthUtils::kGravity);

      kin.pose.position = {1., 2., 3.};
      fp_body->WriteRobotData(kin);

      auto kin_robot = sim_robot.GetKinematics();

      EXPECT_EQ(kin_robot.pose.position, kin.pose.position);
    }
  }
}

TEST(FastPhysicsBody, IsStillGrounded) {
  projectairsim::TestFastPhysicsBody body;
  body.SetMass(2.0);
  body.SetExternalWrench(projectairsim::Wrench({0., 0., 0.}, {0., 0., 0.}));
  body.SetEnvGravity({0, 0, projectairsim::EarthUtils::kGravity});
  body.SetIsGrounded(false);

  // Not grounded stays not grounded
  EXPECT_FALSE(body.IsStillGrounded());

  // Grounded with zero force is still grounded
  body.SetIsGrounded(true);
  EXPECT_TRUE(body.IsStillGrounded());

  // Force a bit less than weight is still grounded
  body.SetExternalWrench(projectairsim::Wrench({0., 0., -18.0}, {0., 0., 0.}));
  EXPECT_TRUE(body.IsStillGrounded());

  // Force a bit more than weight is not still grounded
  body.SetExternalWrench(projectairsim::Wrench({0., 0., -20.0}, {0., 0., 0.}));
  EXPECT_FALSE(body.IsStillGrounded());
}

TEST(FastPhysicsBody, IsLandingCollision) {
  projectairsim::TestFastPhysicsBody body;
  projectairsim::CollisionInfo col_info(false, {0., 0., 0.}, {0., 0., 0.},
                                        {0., 0., 0.}, 0., 0, "obj", 0);
  projectairsim::Kinematics kin;

  body.SetMass(2.0);
  body.SetExternalWrench(projectairsim::Wrench({0., 0., 0.}, {0., 0., 0.}));
  body.SetEnvGravity({0, 0, projectairsim::EarthUtils::kGravity});
  body.SetIsGrounded(false);
  body.SetCollisionInfo(col_info);
  body.SetKinematics(kin);

  // No collision case
  EXPECT_FALSE(body.IsLandingCollision());

  // Collision moving down in correct orientation
  col_info.has_collided = true;
  col_info.normal = {0., 0., -1.};
  body.SetCollisionInfo(col_info);
  kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  kin.twist.linear = {0., 0., 0.1};
  body.SetKinematics(kin);
  EXPECT_TRUE(body.IsLandingCollision());
  EXPECT_TRUE(body.IsStillGrounded());

  // Collision moving down and sideways in correct orientation
  kin.twist.linear = {0., 1., 0.1};
  body.SetKinematics(kin);
  body.SetIsGrounded(false);
  EXPECT_FALSE(body.IsLandingCollision());
  EXPECT_FALSE(body.IsStillGrounded());

  // Resting on a 17 degree slope: hardly moving, a last bit of sideways speed
  // and an angular rate left from the contacts before. It is landed, not in
  // collision response, and stops turning.
  body.SetFriction(0.5);
  col_info.normal = {-0.27, 0.10, -0.9576};
  body.SetCollisionInfo(col_info);
  kin.twist.linear = {0.02, 0.01, 0.01};
  kin.twist.angular = {0.1, 0., 0.};
  body.SetKinematics(kin);
  body.SetIsGrounded(false);
  EXPECT_TRUE(body.IsLandingCollision());
  EXPECT_TRUE(body.IsStillGrounded());
  projectairsim::FastPhysicsModel model;
  EXPECT_EQ(model
                .CalcNextKinematicsGrounded(kin.pose.position,
                                            kin.pose.orientation)
                .twist.angular,
            projectairsim::Vector3::Zero());

  // A wheeled robot creeping up that slope is driving, not resting
  body.SetIsGrounded(false);
  body.SetHasWheels(true);
  EXPECT_FALSE(body.IsLandingCollision());
  body.SetHasWheels(false);

  // The same slope is too steep for less friction, and a faster body slides
  body.SetIsGrounded(false);
  body.SetFriction(0.2);
  EXPECT_FALSE(body.IsLandingCollision());
  body.SetFriction(0.5);
  kin.twist.linear = {0.5, 0., 0.1};
  body.SetKinematics(kin);
  EXPECT_FALSE(body.IsLandingCollision());
  kin.twist.angular = {0., 0., 0.};
  col_info.normal = {0., 0., -1.};
  body.SetCollisionInfo(col_info);

  // Collision moving down in off-axis orientation
  kin.twist.linear = {0., 0., 0.1};
  kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(M_PI / 4, 0., 0.);
  body.SetKinematics(kin);
  body.SetIsGrounded(false);
  EXPECT_FALSE(body.IsLandingCollision());
  EXPECT_FALSE(body.IsStillGrounded());

  // Collision moving down with off-axis collision normal
  kin.twist.linear = {0., 0., 0.1};
  kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  body.SetKinematics(kin);
  col_info.normal = {0., 0.7071, -0.7071};
  body.SetCollisionInfo(col_info);
  body.SetIsGrounded(false);
  EXPECT_FALSE(body.IsLandingCollision());
  EXPECT_FALSE(body.IsStillGrounded());
}

TEST(FastPhysicsBody, NeedsCollisionResponse) {
  projectairsim::TestFastPhysicsBody body;
  projectairsim::CollisionInfo col_info(false, {0., 0., 0.}, {0., 0., 0.},
                                        {0., 0., 0.}, 0., 0, "obj", 0);
  projectairsim::Kinematics kin;
  kin.twist.linear = {0., 0., -1.0};

  // No collision case
  EXPECT_FALSE(body.NeedsCollisionResponse(kin));

  // Not moving into collision case
  col_info.has_collided = true;
  col_info.normal = {0., 0., -1.};
  body.SetCollisionInfo(col_info);
  EXPECT_FALSE(body.NeedsCollisionResponse(kin));

  // Moving into collision case
  kin.twist.linear = {0., 0., 1.0};
  EXPECT_TRUE(body.NeedsCollisionResponse(kin));
}

// -----------------------------------------------------------------------------
// class FastPhysicsModel

TEST(FastPhysicsModel, Constructor) {
  auto model = std::make_unique<projectairsim::FastPhysicsModel>();
  EXPECT_NE(model, nullptr);
}

TEST(FastPhysicsModel, CalcDragWrench) {
  projectairsim::FastPhysicsModel model;
  std::vector<projectairsim::DragFace> drag_faces;

  projectairsim::Vector3 face1_pos = {0., 0., 0.};
  projectairsim::Vector3 face1_normal = {0., 0., 1.};
  drag_faces.emplace_back(face1_pos, face1_normal, 2.0f, 0.5f);

  projectairsim::Vector3 face2_pos = {0., 0., 0.};
  projectairsim::Vector3 face2_normal = {0., 0., -1.};
  drag_faces.emplace_back(face2_pos, face2_normal, 3.0f, 0.5f);

  float air_density = 1.0;
  projectairsim::Vector3 wind_velocity = projectairsim::Vector3::Zero();

  projectairsim::Vector3 ans_force, ans_torque, ave_vel_lin, ave_vel_ang;
  projectairsim::Quaternion orientation;
  projectairsim::Wrench wrench;

  // Zero velocity case
  ave_vel_lin = {0., 0., 0.};
  ave_vel_ang = {0., 0., 0.};
  orientation = projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);

  wrench = model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                                    orientation, air_density, wind_velocity);

  ans_force = {0., 0., 0.};
  ans_torque = {0., 0., 0.};
  EXPECT_EQ(wrench.force, ans_force);
  EXPECT_EQ(wrench.torque, ans_torque);

  // Velocity aligned with drag face
  ave_vel_lin = {0., 0., 2.};

  wrench = model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                                    orientation, air_density, wind_velocity);

  ans_force = {0., 0., -4.};
  ans_torque = {0., 0., 0.};
  EXPECT_EQ(wrench.force, ans_force);
  EXPECT_EQ(wrench.torque, ans_torque);

  ave_vel_lin = {0., 0., -2.};

  wrench = model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                                    orientation, air_density, wind_velocity);

  ans_force = {0., 0., 6.};
  ans_torque = {0., 0., 0.};
  EXPECT_EQ(wrench.force, ans_force);
  EXPECT_EQ(wrench.torque, ans_torque);

  // Velocity perpendicular to drag face
  ave_vel_lin = {1., 1., 0.};

  wrench = model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                                    orientation, air_density, wind_velocity);

  ans_force = {0., 0., 0.};
  ans_torque = {0., 0., 0.};
  EXPECT_EQ(wrench.force, ans_force);
  EXPECT_EQ(wrench.torque, ans_torque);

  // Orientation perpendicular to drag face
  ave_vel_lin = {0., 0., 1.};
  orientation = projectairsim::TransformUtils::ToQuaternion(0., M_PI / 2, 0.);

  wrench = model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                                    orientation, air_density, wind_velocity);

  ans_force = {0., 0., 0.};
  ans_torque = {0., 0., 0.};
  EXPECT_EQ(wrench.force, ans_force);
  EXPECT_EQ(wrench.torque, ans_torque);

  // Make sure wind_velocity affects drag face
  orientation = projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  wind_velocity = projectairsim::Vector3(5.0, 0.0, 0.0);

  auto wrench_nonzero_wind =
      model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                               orientation, air_density, wind_velocity);

  wind_velocity = projectairsim::Vector3::Zero();
  auto wrench_zero_wind =
      model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                               orientation, air_density, wind_velocity);

  EXPECT_NE(wrench_zero_wind.force, wrench_nonzero_wind.force);

  // Torque from drag face position offset
  projectairsim::Vector3 face3_pos = {1., 0., 0.};
  projectairsim::Vector3 face3_normal = {0., 0., 1.};
  drag_faces.emplace_back(face3_pos, face3_normal, 2.0f, 0.5f);

  ave_vel_lin = {0., 0., 2.};
  orientation = projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);

  wrench = model.CalcDragFaceWrench(ave_vel_lin, ave_vel_ang, drag_faces,
                                    orientation, air_density, wind_velocity);

  ans_force = {0., 0., -8.};
  // Drag is only applied in the direction opposing the linear motion of the CG
  // so it does not apply rotational torque. For aerodynamic drag to cause
  // rotational torque, more complex modeling of the center of pressure would be
  // needed to apply the force away from the CG.
  ans_torque = {0., 0., 0.};
  EXPECT_EQ(wrench.force, ans_force);
  EXPECT_EQ(wrench.torque, ans_torque);
}

TEST(FastPhysicsModel, CalcNextKinematicsGrounded) {
  projectairsim::FastPhysicsModel model;
  projectairsim::Vector3 position;
  projectairsim::Quaternion orientation;
  projectairsim::Kinematics kin;

  // Pass-through position, zero velocities/accels
  position = {1.0, 2.0, 3.0};
  orientation =
      projectairsim::TransformUtils::ToQuaternion(M_PI / 4, M_PI / 4, M_PI / 4);
  kin = model.CalcNextKinematicsGrounded(position, orientation);

  EXPECT_FLOAT_EQ(kin.pose.position.x(), 1.0);
  EXPECT_FLOAT_EQ(kin.pose.position.y(), 2.0);
  EXPECT_FLOAT_EQ(kin.pose.position.z(), 3.0);

  auto ans_orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., M_PI / 4);
  EXPECT_FLOAT_EQ(kin.pose.orientation.w(), ans_orientation.w());
  EXPECT_FLOAT_EQ(kin.pose.orientation.x(), ans_orientation.x());
  EXPECT_FLOAT_EQ(kin.pose.orientation.y(), ans_orientation.y());
  EXPECT_FLOAT_EQ(kin.pose.orientation.z(), ans_orientation.z());

  EXPECT_EQ(kin.twist.linear, projectairsim::Vector3::Zero());
  EXPECT_EQ(kin.twist.angular, projectairsim::Vector3::Zero());
  EXPECT_EQ(kin.accels.linear, projectairsim::Vector3::Zero());
  EXPECT_EQ(kin.accels.angular, projectairsim::Vector3::Zero());
}

TEST(FastPhysicsModel, CalcNextKinematicsNoCollision) {
  projectairsim::FastPhysicsModel model;
  auto body = std::make_shared<projectairsim::TestFastPhysicsBody>();
  auto fp_body = std::static_pointer_cast<projectairsim::FastPhysicsBody>(body);
  float test_mass = 2.0;
  body->SetMass(test_mass);
  body->SetInertia(projectairsim::Matrix3x3::Identity());
  body->SetExternalWrench(projectairsim::Wrench({0., 0., 0.}, {0., 0., 0.}));
  body->SetEnvGravity({0, 0, projectairsim::EarthUtils::kGravity});
  body->SetIsGrounded(false);

  projectairsim::Kinematics init_kin, kin;

  // Fall by gravity from zero accel
  init_kin.pose.position = {0., 0., -10.0};
  init_kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  init_kin.twist.linear = {0., 0., 0.};
  init_kin.twist.angular = {0., 0., 0.};
  init_kin.accels.linear = {0., 0., 0.};
  init_kin.accels.angular = {0., 0., 0.};
  body->SetKinematics(init_kin);

  kin = model.CalcNextKinematicsNoCollision(1.0f, fp_body);

  // Note: Current algorithm calculates pose from prev velocities/accels
  EXPECT_FLOAT_EQ(kin.pose.position.z(), -10.0);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 4.9033251);
  EXPECT_FLOAT_EQ(kin.accels.linear.z(), projectairsim::EarthUtils::kGravity);

  // Step again to see pose update from prev velocities/accels
  body->SetKinematics(kin);
  kin = model.CalcNextKinematicsNoCollision(1.0f, fp_body);

  EXPECT_FLOAT_EQ(kin.pose.position.z(), -0.19334984);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 14.709975);
  EXPECT_FLOAT_EQ(kin.accels.linear.z(), projectairsim::EarthUtils::kGravity);

  // Hover by balancing wrench with gravity
  body->SetKinematics(init_kin);
  auto balance_force = test_mass * projectairsim::EarthUtils::kGravity;
  body->SetExternalWrench(
      projectairsim::Wrench({0., 0., -balance_force}, {0., 0., 0.}));

  kin = model.CalcNextKinematicsNoCollision(1.0f, fp_body);

  EXPECT_FLOAT_EQ(kin.pose.position.z(), -10.0);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 0.0);
  EXPECT_FLOAT_EQ(kin.accels.linear.z(), 0.0);

  // Hover and move sideways
  body->SetKinematics(init_kin);
  body->SetExternalWrench(
      projectairsim::Wrench({10., 0., -balance_force}, {0., 0., 0.}));

  kin = model.CalcNextKinematicsNoCollision(1.0f, fp_body);

  // Note: Current algorithm calculates pose from prev velocities/accels
  EXPECT_FLOAT_EQ(kin.pose.position.x(), 0.0);
  EXPECT_FLOAT_EQ(kin.pose.position.y(), 0.0);
  EXPECT_FLOAT_EQ(kin.pose.position.z(), -10.0);
  EXPECT_FLOAT_EQ(kin.twist.linear.x(), 2.5);
  EXPECT_FLOAT_EQ(kin.twist.linear.y(), 0.0);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 0.0);
  EXPECT_FLOAT_EQ(kin.accels.linear.z(), 0.0);

  // Step again to see pose update from prev velocities/accels
  body->SetKinematics(kin);
  kin = model.CalcNextKinematicsNoCollision(1.0f, fp_body);

  EXPECT_FLOAT_EQ(kin.pose.position.x(), 5.0);
  EXPECT_FLOAT_EQ(kin.pose.position.y(), 0.0);
  EXPECT_FLOAT_EQ(kin.pose.position.z(), -10.0);
  EXPECT_FLOAT_EQ(kin.twist.linear.x(), 7.5);
  EXPECT_FLOAT_EQ(kin.twist.linear.y(), 0.0);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 0.0);
  EXPECT_FLOAT_EQ(kin.accels.linear.z(), 0.0);

  // TODO Add more detailed tests for drag, angular components, etc.
}

TEST(FastPhysicsModel, CalcNextKinematicsWithCollision) {
  projectairsim::FastPhysicsModel model;
  auto body = std::make_shared<projectairsim::TestFastPhysicsBody>();
  auto fp_body = std::static_pointer_cast<projectairsim::FastPhysicsBody>(body);
  float test_mass = 2.0;
  body->SetMass(test_mass);
  body->SetInertia(projectairsim::Matrix3x3::Identity());
  body->SetRestitution(0.5);
  body->SetFriction(0.5);

  projectairsim::Kinematics init_kin, kin;
  projectairsim::CollisionInfo col_info;

  // Vertical collision aligned, zero velocity -> set pos to col_info.pos
  init_kin.pose.position = {0., 0., -9.0};
  init_kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  init_kin.twist.linear = {0., 0., 0.};
  init_kin.twist.angular = {0., 0., 0.};
  init_kin.accels.linear = {0., 0., 0.};
  init_kin.accels.angular = {0., 0., 0.};
  body->SetKinematics(init_kin);

  col_info.normal = {0., 0., -1.};
  col_info.position = {0., 0., -10.0};
  col_info.impact_point = {0., 0., -9.0};
  col_info.penetration_depth = 0.;
  body->SetCollisionInfo(col_info);

  kin = model.CalcNextKinematicsWithCollision(1.0f, fp_body);

  EXPECT_EQ(kin.accels.linear, projectairsim::Vector3::Zero());
  EXPECT_EQ(kin.accels.angular, projectairsim::Vector3::Zero());

  EXPECT_FLOAT_EQ(kin.twist.linear.x(), 0.);
  EXPECT_FLOAT_EQ(kin.twist.linear.y(), 0.);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 0.);

  EXPECT_EQ(kin.twist.angular, projectairsim::Vector3::Zero());

  EXPECT_FLOAT_EQ(kin.pose.position.x(), 0.);
  EXPECT_FLOAT_EQ(kin.pose.position.y(), 0.);
  EXPECT_FLOAT_EQ(kin.pose.position.z(), -10.);

  // Vertical collision aligned, with velocity -> reflect restitution to vel
  init_kin.pose.position = {0., 0., -9.0};
  init_kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  init_kin.twist.linear = {0., 0., 2.};
  init_kin.twist.angular = {0., 0., 0.};
  init_kin.accels.linear = {0., 0., 0.};
  init_kin.accels.angular = {0., 0., 0.};
  body->SetKinematics(init_kin);

  col_info.normal = {0., 0., -1.};
  col_info.position = {0., 0., -10.0};
  col_info.impact_point = {0., 0., -9.0};
  col_info.penetration_depth = 0.;
  body->SetCollisionInfo(col_info);

  kin = model.CalcNextKinematicsWithCollision(1.0f, fp_body);

  EXPECT_EQ(kin.accels.linear, projectairsim::Vector3::Zero());
  EXPECT_EQ(kin.accels.angular, projectairsim::Vector3::Zero());

  EXPECT_FLOAT_EQ(kin.twist.linear.x(), 0.);
  EXPECT_FLOAT_EQ(kin.twist.linear.y(), 0.);
  EXPECT_LT(kin.twist.linear.z(), 2.);  // should be reversing speed

  EXPECT_EQ(kin.twist.angular, projectairsim::Vector3::Zero());

  EXPECT_FLOAT_EQ(kin.pose.position.x(), 0.);
  EXPECT_FLOAT_EQ(kin.pose.position.y(), 0.);
  EXPECT_LT(kin.pose.position.z(), -10.);  // should bounce up

  // Tangential collision, with velocity -> reflect friction to vel
  init_kin.pose.position = {0., 0., -9.0};
  init_kin.pose.orientation =
      projectairsim::TransformUtils::ToQuaternion(0., 0., 0.);
  init_kin.twist.linear = {2., 0., 0.};
  init_kin.twist.angular = {0., 0., 0.};
  init_kin.accels.linear = {0., 0., 0.};
  init_kin.accels.angular = {0., 0., 0.};
  body->SetKinematics(init_kin);

  col_info.normal = {0., 0., -1.};
  col_info.position = {0., 0., -10.0};
  col_info.impact_point = {0., 0., -9.0};
  col_info.penetration_depth = 0.;
  body->SetCollisionInfo(col_info);

  kin = model.CalcNextKinematicsWithCollision(1.0f, fp_body);

  EXPECT_EQ(kin.accels.linear, projectairsim::Vector3::Zero());
  EXPECT_EQ(kin.accels.angular, projectairsim::Vector3::Zero());

  EXPECT_LT(kin.twist.linear.x(), 2.);  // friction causes slowdown
  EXPECT_FLOAT_EQ(kin.twist.linear.y(), 0.);
  EXPECT_FLOAT_EQ(kin.twist.linear.z(), 0.);

  EXPECT_FLOAT_EQ(kin.twist.angular.x(), 0.);
  EXPECT_LT(kin.twist.angular.y(), 0.);  // friction causes pitch
  EXPECT_FLOAT_EQ(kin.twist.angular.z(), 0.);

  EXPECT_GT(kin.pose.position.x(), 0.);  // horizontal motion continues
  EXPECT_FLOAT_EQ(kin.pose.position.y(), 0.);
  EXPECT_FLOAT_EQ(kin.pose.position.z(), -10.);  // collision sets z pos
}

TEST(FastPhysicsModel, StepPhysicsBody) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_config);
  auto& scene = simulator.GetScene();
  auto actors = scene.GetActors();
  EXPECT_EQ(actors.size(), 1);

  for (auto actor_ref : actors) {
    if (actor_ref.get().GetType() == projectairsim::ActorType::kRobot) {
      auto& sim_robot = dynamic_cast<projectairsim::Robot&>(actor_ref.get());
      auto fp_body =
          std::make_shared<projectairsim::FastPhysicsBody>(sim_robot);
      projectairsim::FastPhysicsModel model;
      projectairsim::Kinematics kin_body, kin_robot;
      float vel_linear_z_robot;

      model.StepPhysicsBody(1.0, fp_body);
      kin_body = fp_body->GetKinematics();
      kin_robot = sim_robot.GetKinematics();
      vel_linear_z_robot = kin_robot.twist.linear.z();

      // On first step, fp_body kinematics gets set to robot's initial kin
      EXPECT_FLOAT_EQ(kin_body.pose.position.x(), 0);
      EXPECT_FLOAT_EQ(kin_body.pose.position.y(), 0);
      EXPECT_FLOAT_EQ(kin_body.pose.position.z(), -4);
      EXPECT_FLOAT_EQ(kin_body.twist.linear.z(), 0.0);

      // On first step, robot kinematics gets a new linear z vel from gravity
      EXPECT_FLOAT_EQ(kin_robot.pose.position.x(), 0);
      EXPECT_FLOAT_EQ(kin_robot.pose.position.y(), 0);
      EXPECT_FLOAT_EQ(kin_robot.pose.position.z(), -4);
      EXPECT_NE(vel_linear_z_robot, 0.0);

      model.StepPhysicsBody(1.0, fp_body);
      kin_body = fp_body->GetKinematics();
      kin_robot = sim_robot.GetKinematics();

      // On second step, fp_body kinematics gets set to robot's prev linear z
      // vel, and robot gets another new linear z vel from gravity
      EXPECT_FLOAT_EQ(kin_body.twist.linear.z(), vel_linear_z_robot);
      EXPECT_NE(kin_robot.twist.linear.z(), vel_linear_z_robot);
    }
  }
}

// -----------------------------------------------------------------------------
// CalcNextKinematicsWithWheels(): differential-drive yaw model (issue #633)

namespace {

// Returns the robot actor in a loaded scene with exactly one robot.
projectairsim::Robot& GetSoleRobot(projectairsim::Simulator& simulator) {
  auto& scene = simulator.GetScene();
  auto actors = scene.GetActors();
  for (auto actor_ref : actors) {
    if (actor_ref.get().GetType() == projectairsim::ActorType::kRobot) {
      return dynamic_cast<projectairsim::Robot&>(actor_ref.get());
    }
  }
  throw std::runtime_error("no robot actor in scene");
}

}  // namespace

TEST(FastPhysicsBody, InitializeFastPhysicsBodyTrackWidth) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_diffdrive_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);
  projectairsim::TestFastPhysicsBody body(sim_robot);

  // Wheel origins are X = +-0.6, Y = +-0.5 (see
  // physics_test_rover_config.hpp), so rover_length_ (front-to-rear, via the
  // existing X-offset pattern) is 1.2 m and track_width_ (left-to-right, the
  // new Y-offset pattern added for issue #633) is 1.0 m.
  EXPECT_FLOAT_EQ(body.GetRoverLength(), 1.2f);
  EXPECT_FLOAT_EQ(body.GetTrackWidth(), 1.0f);
}

TEST(FastPhysicsBody, InitializeFastPhysicsBodyDegenerateTrackWidthThrows) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(
      physics_test_degenerate_trackwidth_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);

  // All four wheels share Y = 0.0 (see
  // physics_test_degenerate_trackwidth_rover_config), so track_width_
  // resolves to 0 and this rover has no steering wheel -- the
  // CalcNextKinematicsWithWheels() differential-drive branch would divide
  // by that 0 every tick. Construction must reject this loudly instead.
  EXPECT_THROW(projectairsim::TestFastPhysicsBody body(sim_robot),
               std::runtime_error);
}

TEST(FastPhysicsBody, InitializeFastPhysicsBodyTwoWheelsDegenerateThrows) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_two_wheel_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);

  // Only two wheels exist (see physics_test_two_wheel_rover_config), both at
  // Y = 0.0, so the primary wheels[0]-vs-[1] track_width_ difference is 0
  // and the fallback that reads wheels[2] must not run -- there is no third
  // wheel. track_width_ should end up 0 exactly like the four-wheel
  // degenerate case, not read out-of-bounds memory, and construction must
  // still reject the resulting non-positive track_width_.
  EXPECT_THROW(projectairsim::TestFastPhysicsBody body(sim_robot),
               std::runtime_error);
}

TEST(FastPhysicsBody, InitializeFastPhysicsBodyNearZeroTrackWidthThrows) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_near_zero_trackwidth_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);

  // Y offsets differ by only 1e-6 m (see
  // physics_test_near_zero_trackwidth_rover_config), so track_width_
  // resolves to a tiny positive value that passes a plain "<= 0" check but
  // is far below any plausible physical wheel separation. Construction
  // must reject it via the epsilon floor, the same as the exactly-zero
  // case above.
  EXPECT_THROW(projectairsim::TestFastPhysicsBody body(sim_robot),
               std::runtime_error);
}

TEST(FastPhysicsBody, InitializeFastPhysicsBodyOneWheelDoesNotReadOutOfBounds) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_one_wheel_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);

  // Only one wheel exists (see physics_test_one_wheel_rover_config), so the
  // wheels[0]-vs-[1] rover_length_/track_width_ derivation must not read
  // wheels[1] -- there is no second wheel. track_width_ should end up at
  // its 0.f default, which is non-positive, so construction must still
  // reject it (this wheel is non-steering) exactly like the multi-wheel
  // degenerate cases above -- not crash or read out-of-bounds memory.
  EXPECT_THROW(projectairsim::TestFastPhysicsBody body(sim_robot),
               std::runtime_error);
}

TEST(FastPhysicsModel, CalcNextKinematicsWithWheelsDifferentialDrive) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_diffdrive_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);

  auto fp_body = std::make_shared<projectairsim::FastPhysicsBody>(sim_robot);
  fp_body->ReadRobotData();  // load kinematics_ from the robot's spawn pose

  // Drive each side's wheels directly (bypassing the controller) with a
  // known engine signal for a single Euler step from rest.
  // Wheel::Impl::UpdateActuatorOutput (core_sim/src/actuators/wheel.cpp),
  // with this config's "smoothing-tc": 0.0 (instant filter passthrough) and
  // rotating_speed_ starting at 0 (so the friction term is 0 on this first
  // call), gives an exact, non-approximated result:
  //   rotating_speed = dt_wheel_sec * (engine_signal * 100 * 0.5) / 0.125
  //                  = 400 * dt_wheel_sec * engine_signal
  const TimeNano kDtWheelNanos = 1'000'000;  // 1 ms
  const float kDtWheelSec = kDtWheelNanos / 1.0e9f;
  const float kLeftSignal = 0.06f;   // Wheel_FL/Wheel_RL (y = -0.5)
  const float kRightSignal = 0.02f;  // Wheel_FR/Wheel_RR (y = +0.5)

  auto wheels = sim_robot.GetWheels();
  ASSERT_EQ(wheels.size(), 4u);
  for (auto* wheel : wheels) {
    float y_offset = wheel->GetWheelSettings().origin_setting.translation_.y();
    float signal = (y_offset < 0) ? kLeftSignal : kRightSignal;
    wheel->UpdateActuatorOutput(std::vector<float>{signal}, kDtWheelNanos);
  }

  const float kWheelRadius = 0.457f;  // WheelSetting::radius_ (core_sim, not
                                      // configurable -- see wheel.hpp)
  const float kExpectedRotSpeedLeft = 400.0f * kDtWheelSec * kLeftSignal;
  const float kExpectedRotSpeedRight = 400.0f * kDtWheelSec * kRightSignal;
  const float kExpectedVLeft = kWheelRadius * kExpectedRotSpeedLeft;
  const float kExpectedVRight = kWheelRadius * kExpectedRotSpeedRight;
  const float kExpectedSpeed = 0.5f * (kExpectedVLeft + kExpectedVRight);
  const float kTrackWidth = 1.0f;
  // See fast_physics.cpp's CalcNextKinematicsWithWheels() comment: this
  // sim's body frame is X-forward/Y-right (NED), so yaw_rate is
  // (v_left - v_right) / track_width, not (v_right - v_left) / track_width
  // as in Autopilot/cobra_flex/kinematics.py's X-forward/Y-left convention
  // -- confirmed against that independent implementation by
  // crosscheck_diffdrive.py (see the fork PR description).
  const float kExpectedYawRate =
      (kExpectedVLeft - kExpectedVRight) / kTrackWidth;
  ASSERT_GT(std::abs(kExpectedYawRate), 0.0f)
      << "test wheel signals must be asymmetric";

  projectairsim::FastPhysicsModel model;
  const TimeSec kDtSec = 0.01f;
  auto kin = model.CalcNextKinematicsWithWheels(kDtSec, fp_body,
                                                 projectairsim::Vector3(0, 0, 0));

  // Before this patch, a non-steering rover's yaw never changed (issue
  // #633's live repro: --phase spin --angular 0.5 held yaw at exactly
  // 0.000). Confirm it now does, and by the expected amount.
  EXPECT_NEAR(kin.twist.angular.z(), kExpectedYawRate, 1e-4f);
  EXPECT_NE(kin.twist.angular.z(), 0.0f);

  // Forward speed is the average of both sides (fixing the old
  // first-engine-connected-wheel-only read), not just one wheel's speed.
  EXPECT_NEAR(kin.pose.position.x(), kExpectedSpeed * kDtSec, 1e-6f);
  EXPECT_NEAR(kin.pose.position.y(), 0.0f, 1e-6f);  // yaw starts at 0
}

TEST(FastPhysicsModel,
    CalcNextKinematicsWithWheelsDifferentialDriveEngineDisabled) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(
      physics_test_diffdrive_rover_engine_disabled_config);
  auto& sim_robot = GetSoleRobot(simulator);

  auto fp_body = std::make_shared<projectairsim::FastPhysicsBody>(sim_robot);
  fp_body->ReadRobotData();

  // Wheel_RR_actuator (Y = +0.5, right side) has "engine": false (see
  // physics_test_diffdrive_rover_engine_disabled_config). Drive it with a
  // signal far from Wheel_FR_actuator's -- if the differential-drive branch
  // still folded it into the right-side average (the pre-fix behavior,
  // reading the always-true Wheel::IsEngineConnected() instead of the
  // config-loaded GetWheelSettings().engine_connected_), the right-side
  // speed computed below would reflect that signal too.
  const TimeNano kDtWheelNanos = 1'000'000;  // 1 ms
  const float kDtWheelSec = kDtWheelNanos / 1.0e9f;
  const float kLeftSignal = 0.06f;          // Wheel_FL/Wheel_RL (y = -0.5)
  const float kRightEngineSignal = 0.02f;   // Wheel_FR (y = +0.5, engine true)
  const float kRightDisabledSignal = 0.9f;  // Wheel_RR (y = +0.5, engine false)

  auto wheels = sim_robot.GetWheels();
  ASSERT_EQ(wheels.size(), 4u);
  for (auto* wheel : wheels) {
    float y_offset = wheel->GetWheelSettings().origin_setting.translation_.y();
    float signal;
    if (y_offset < 0) {
      signal = kLeftSignal;
    } else if (wheel->GetWheelSettings().engine_connected_) {
      signal = kRightEngineSignal;
    } else {
      signal = kRightDisabledSignal;
    }
    wheel->UpdateActuatorOutput(std::vector<float>{signal}, kDtWheelNanos);
  }

  const float kWheelRadius = 0.457f;
  const float kExpectedRotSpeedLeft = 400.0f * kDtWheelSec * kLeftSignal;
  const float kExpectedRotSpeedRight =
      400.0f * kDtWheelSec * kRightEngineSignal;
  const float kExpectedVLeft = kWheelRadius * kExpectedRotSpeedLeft;
  const float kExpectedVRight = kWheelRadius * kExpectedRotSpeedRight;
  const float kExpectedSpeed = 0.5f * (kExpectedVLeft + kExpectedVRight);
  const float kTrackWidth = 1.0f;
  const float kExpectedYawRate =
      (kExpectedVLeft - kExpectedVRight) / kTrackWidth;

  projectairsim::FastPhysicsModel model;
  const TimeSec kDtSec = 0.01f;
  auto kin = model.CalcNextKinematicsWithWheels(kDtSec, fp_body,
                                                 projectairsim::Vector3(0, 0, 0));

  // If Wheel_RR's "engine": false were ignored, its large
  // kRightDisabledSignal would pull v_right -- and therefore both yaw rate
  // and forward speed -- well away from these expected values, which are
  // computed from Wheel_FR alone.
  EXPECT_NEAR(kin.twist.angular.z(), kExpectedYawRate, 1e-4f);
  EXPECT_NEAR(kin.pose.position.x(), kExpectedSpeed * kDtSec, 1e-6f);
}

TEST(FastPhysicsModel,
    CalcNextKinematicsWithWheelsDifferentialDriveCenterlineWheel) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(
      physics_test_diffdrive_rover_centerline_wheel_config);
  auto& sim_robot = GetSoleRobot(simulator);

  auto fp_body = std::make_shared<projectairsim::FastPhysicsBody>(sim_robot);
  fp_body->ReadRobotData();

  // Wheel_C_actuator sits at Y = 0.0 (see
  // physics_test_diffdrive_rover_centerline_wheel_config), matching neither
  // the "< 0" nor "> 0" grouping. Drive all three wheels with distinct
  // signals so a dropped or misgrouped centerline wheel changes the result.
  const TimeNano kDtWheelNanos = 1'000'000;  // 1 ms
  const float kDtWheelSec = kDtWheelNanos / 1.0e9f;
  const float kLeftSignal = 0.06f;    // Wheel_L (y = -0.5)
  const float kRightSignal = 0.02f;   // Wheel_R (y = +0.5)
  const float kCenterSignal = 0.04f;  // Wheel_C (y = 0.0)

  auto wheels = sim_robot.GetWheels();
  ASSERT_EQ(wheels.size(), 3u);
  for (auto* wheel : wheels) {
    float y_offset = wheel->GetWheelSettings().origin_setting.translation_.y();
    float signal = (y_offset < 0)   ? kLeftSignal
                    : (y_offset > 0) ? kRightSignal
                                     : kCenterSignal;
    wheel->UpdateActuatorOutput(std::vector<float>{signal}, kDtWheelNanos);
  }

  const float kWheelRadius = 0.457f;
  const float kExpectedVLeft =
      kWheelRadius * (400.0f * kDtWheelSec * kLeftSignal);
  const float kExpectedVRight =
      kWheelRadius * (400.0f * kDtWheelSec * kRightSignal);
  const float kExpectedVCenter =
      kWheelRadius * (400.0f * kDtWheelSec * kCenterSignal);
  const float kTrackWidth = 1.0f;

  // Yaw rate must come only from the left/right asymmetry -- the
  // centerline wheel carries no left/right information and must not shift
  // it either way.
  const float kExpectedYawRate =
      (kExpectedVLeft - kExpectedVRight) / kTrackWidth;
  // Forward speed folds in all three groups equally (see the fix's comment
  // in fast_physics.cpp): with a centerline wheel present, this is the mean
  // of the three groups' average speeds, not just the two sides'.
  const float kExpectedSpeed =
      (kExpectedVLeft + kExpectedVRight + kExpectedVCenter) / 3.0f;

  projectairsim::FastPhysicsModel model;
  const TimeSec kDtSec = 0.01f;
  auto kin = model.CalcNextKinematicsWithWheels(kDtSec, fp_body,
                                                 projectairsim::Vector3(0, 0, 0));

  EXPECT_NEAR(kin.twist.angular.z(), kExpectedYawRate, 1e-4f);
  EXPECT_NEAR(kin.pose.position.x(), kExpectedSpeed * kDtSec, 1e-6f);
  EXPECT_NEAR(kin.pose.position.y(), 0.0f, 1e-6f);  // yaw starts at 0
}

TEST(FastPhysicsModel,
     CalcNextKinematicsWithWheelsDifferentialDriveCenterlineNoLeft) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(
      physics_test_diffdrive_rover_centerline_no_left_config);
  auto& sim_robot = GetSoleRobot(simulator);

  auto fp_body = std::make_shared<projectairsim::FastPhysicsBody>(sim_robot);
  fp_body->ReadRobotData();

  // No wheel exists at Y < 0 at all (see
  // physics_test_diffdrive_rover_centerline_no_left_config) -- only a right
  // wheel (Y = +0.5) and a centerline wheel (Y = 0.0). Forward speed must
  // average just those two groups' speeds, not divide by a fixed count
  // that assumes a left group is always present.
  const TimeNano kDtWheelNanos = 1'000'000;  // 1 ms
  const float kDtWheelSec = kDtWheelNanos / 1.0e9f;
  const float kRightSignal = 0.02f;   // Wheel_R (y = +0.5)
  const float kCenterSignal = 0.04f;  // Wheel_C (y = 0.0)

  auto wheels = sim_robot.GetWheels();
  ASSERT_EQ(wheels.size(), 2u);
  for (auto* wheel : wheels) {
    float y_offset = wheel->GetWheelSettings().origin_setting.translation_.y();
    float signal = (y_offset > 0) ? kRightSignal : kCenterSignal;
    wheel->UpdateActuatorOutput(std::vector<float>{signal}, kDtWheelNanos);
  }

  const float kWheelRadius = 0.457f;
  const float kExpectedVRight =
      kWheelRadius * (400.0f * kDtWheelSec * kRightSignal);
  const float kExpectedVCenter =
      kWheelRadius * (400.0f * kDtWheelSec * kCenterSignal);
  const float kTrackWidth = 0.5f;

  // v_left is 0 because there is no left wheel, not because a left wheel
  // is running at 0 speed -- it must not be folded into the forward-speed
  // average as if it were a real reading.
  const float kExpectedYawRate = (0.0f - kExpectedVRight) / kTrackWidth;
  const float kExpectedSpeed = (kExpectedVRight + kExpectedVCenter) / 2.0f;

  projectairsim::FastPhysicsModel model;
  const TimeSec kDtSec = 0.01f;
  auto kin = model.CalcNextKinematicsWithWheels(kDtSec, fp_body,
                                                 projectairsim::Vector3(0, 0, 0));

  EXPECT_NEAR(kin.twist.angular.z(), kExpectedYawRate, 1e-4f);
  EXPECT_NEAR(kin.pose.position.x(), kExpectedSpeed * kDtSec, 1e-6f);
  EXPECT_NEAR(kin.pose.position.y(), 0.0f, 1e-6f);  // yaw starts at 0
}

TEST(FastPhysicsModel, CalcNextKinematicsWithWheelsAckermannUnaffected) {
  projectairsim::Simulator simulator;
  simulator.LoadSceneWithJSON(physics_test_ackermann_rover_config);
  auto& sim_robot = GetSoleRobot(simulator);

  auto fp_body = std::make_shared<projectairsim::FastPhysicsBody>(sim_robot);
  fp_body->ReadRobotData();

  // Wheel_FL_actuator is the only steering-capable wheel in this config (see
  // physics_test_rover_config.hpp) and is also the first engine-connected
  // wheel in actuator-order, so it alone determines rover_speed and
  // rover_steering under the pre-existing Ackermann formula -- the other
  // three wheels' speeds must be ignored, exactly as before this patch.
  const TimeNano kDtWheelNanos = 1'000'000;  // 1 ms
  const float kDtWheelSec = kDtWheelNanos / 1.0e9f;
  const float kFrontLeftEngineSignal = 0.05f;
  const float kFrontLeftSteeringSignal = 0.5f;  // -> steering = 0.5 * pi/4
  const float kOtherWheelsEngineSignal = 0.9f;  // must be ignored

  // Wheel::IsSteeringConnected() can't be used here -- it always returns
  // true (see fast_physics.cpp's CalcNextKinematicsWithWheels() comment) --
  // so, like that new gate, this test identifies the steering wheel from
  // the config-loaded GetWheelSettings().steering_connected_ instead.
  auto wheels = sim_robot.GetWheels();
  ASSERT_EQ(wheels.size(), 4u);
  int steering_wheel_count = 0;
  for (auto* wheel : wheels) {
    if (wheel->GetWheelSettings().steering_connected_) {
      ++steering_wheel_count;
      wheel->UpdateActuatorOutput(
          std::vector<float>{kFrontLeftEngineSignal, kFrontLeftSteeringSignal},
          kDtWheelNanos);
    } else {
      wheel->UpdateActuatorOutput(std::vector<float>{kOtherWheelsEngineSignal},
                                  kDtWheelNanos);
    }
  }
  ASSERT_EQ(steering_wheel_count, 1);

  const float kWheelRadius = 0.457f;
  const float kExpectedRoverSpeed =
      kWheelRadius * (400.0f * kDtWheelSec * kFrontLeftEngineSignal);
  const float kExpectedSteering =
      kFrontLeftSteeringSignal * static_cast<float>(M_PI) / 4.0f;
  const float kRoverLength = 1.2f;

  projectairsim::FastPhysicsModel model;
  const TimeSec kDtSec = 0.01f;
  auto kin = model.CalcNextKinematicsWithWheels(kDtSec, fp_body,
                                                 projectairsim::Vector3(0, 0, 0));

  const float kExpectedDYaw =
      std::atan2(kExpectedRoverSpeed * std::sin(kExpectedSteering) * kDtSec,
                kRoverLength);
  EXPECT_NEAR(kin.twist.angular.z(), kExpectedDYaw / kDtSec, 1e-4f);
  EXPECT_NEAR(kin.pose.position.x(), kExpectedRoverSpeed * kDtSec, 1e-6f);
}

// TODO TEST(FastPhysicsModel, SetWrenchesOnPhysicsBody) {}